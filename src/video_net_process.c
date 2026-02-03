#include "video_net_process.h"
#include "image_process.h"

#include <sys/time.h>  // 必须的，包含 struct timeval 和 gettimeofday
#include <unistd.h>    // 可选的，但通常需要用于其他系统调用
#include <stdint.h>    // 为了 int64_t 类型


// 获取当前时间戳（毫秒）
int64_t get_current_timestamp_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

VideoProcessContext *video_process_create(int worker_count)
{
    VideoProcessContext *ctx = (VideoProcessContext *)calloc(1, sizeof(VideoProcessContext));

    if (ctx == NULL)
    {
        return NULL;
    }

    ctx->worker_count = worker_count;
    ctx->input_buffer = NULL;
    ctx->output_buffer = NULL;
    ctx->is_opened = 0;

    return ctx;
}

VideoResult video_process_destroy(VideoProcessContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    video_process_close(ctx);
    free(ctx);

    return VIDEO_SUCCESS;
}


// 处理工作线程
void *process_worker_thread(void *arg)
{
    VideoProcessContext *ctx = (VideoProcessContext *)arg;
    int thread_id = *(int *)arg; // 简化处理，实际应该传递线程ID

    printf("Process worker thread %d started\n", thread_id);

    while (ctx->is_opened)
    {
        ImageFrame frame;

        // 从输入缓冲区获取帧
        if (buffer_pop(ctx->input_buffer, &frame) == 0)
        {
            double x[100];
            double y[100];
            double z[100];
            
            ctx->count = 0;
            int ret = process_image_frame_distance(ctx, &frame, x, y, z, &ctx->count);
            printf("ctx->process_ctx_->count:%d",ctx->count);

            if(ret<0)
            {
                continue;
            }

            for(int i=0; i<ctx->count; i++)
            {
                ctx->distance[i].timestamp = get_current_timestamp_ms();
                ctx->distance[i].xplacement = x[i];
                ctx->distance[i].yplacement = y[i];
            }

            // 推送到输出缓冲区
            if (ctx->output_buffer)
            {
                if (buffer_push(ctx->output_buffer, frame) != 0)
                {
                    // 推送失败，释放内存
                    free(frame.data);
                    pthread_mutex_lock(&ctx->stats_mutex);
                    ctx->failed_frames++;
                    pthread_mutex_unlock(&ctx->stats_mutex);
                }
                else
                {
                    pthread_mutex_lock(&ctx->stats_mutex);
                    ctx->processed_frames++;
                    pthread_mutex_unlock(&ctx->stats_mutex);
                }
            }
            else
            {
                free(frame.data);
            }
        }
        else
        {
            usleep(1000);
        }
    }

    printf("Process worker thread %d stopped\n", thread_id);
    return NULL;
}

VideoResult video_process_open(VideoProcessContext *ctx)
{
    if (!ctx || !ctx->input_buffer)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

    // 初始化 H.264 解码器
    ctx->codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    // ctx->codec = avcodec_find_decoder_by_name("h264_rkmpp");
    printf("\n!!!!H.264 编码器:%s!\n",ctx->codec->name);

    ctx->codec_ctx = avcodec_alloc_context3(ctx->codec);
    if (!ctx->codec || !ctx->codec_ctx) {
        avcodec_free_context(&ctx->codec_ctx);
    }

    // 配置解码器参数
    ctx->codec_ctx->width = 1280;
    ctx->codec_ctx->height = 720;
    ctx->codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;  // H.264 解码默认输出 YUV420P
    ctx->codec_ctx->codec_id = AV_CODEC_ID_H264;

    // 打开解码器
    if (avcodec_open2(ctx->codec_ctx, ctx->codec, nullptr) < 0) {
        avcodec_free_context(&ctx->codec_ctx);
    }

    // ctx->pkt = av_packet_alloc();
    // ctx->yuv_frame = av_frame_alloc();
    // ctx->bgr_frame = av_frame_alloc();

    // 初始化格式转换器（YUV420P → BGR24）
    ctx->sws_ctx = sws_getContext(
       1280, 720, AV_PIX_FMT_YUV420P,  // 源格式
        1280, 720, AV_PIX_FMT_BGR24,    // 目标格式（OpenCV 兼容）
        SWS_BILINEAR, nullptr, nullptr, nullptr                   // 插值算法
    );

    ctx->is_opened = 1;

    // 创建多线程
    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (pthread_create(&ctx->worker_threads[i], NULL, process_worker_thread, ctx) != 0)
        {
            // 创建失败，停止已创建的线程
            ctx->is_opened = 0;
            for (int j = 0; j < i; j++)
            {
                pthread_join(ctx->worker_threads[j], NULL);
            }
            return VIDEO_ERROR_ALLOC_FAILED;
        }
    }
    printf("Process module started with %d worker threads\n", ctx->worker_count);

    return VIDEO_SUCCESS;
}

VideoResult video_process_close(VideoProcessContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (!ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

        ctx->is_opened = 0;

    // 销毁多线程
    for (int i = 0; i < ctx->worker_count; i++)
    {
        pthread_join(ctx->worker_threads[i], NULL);
    }

    avcodec_free_context(&ctx->codec_ctx);
    sws_freeContext(ctx->sws_ctx);
    // av_frame_free(&ctx->bgr_frame);
    // av_frame_free(&ctx->yuv_frame);
    // av_packet_free(&ctx->pkt);

    ctx->is_opened = 0;

    return VIDEO_SUCCESS;
}

VideoResult video_process_set_buffers(VideoProcessContext *ctx, PipelineBuffer *input, PipelineBuffer *output)
{
    if (!ctx || !input || !output)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->input_buffer = input;
    ctx->output_buffer = output;

    return VIDEO_SUCCESS;
}
