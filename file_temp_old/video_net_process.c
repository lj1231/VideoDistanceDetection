#include "video_net_process.h"
#include "image_process.h"

#include <sys/time.h>
#include <unistd.h>
#include <stdint.h>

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

int video_process_init(VideoProcessContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->decoder_config = decoder_params_config_load("../../../config/decoder_config.txt");
    ctx->detect_config = detect_params_config_load("../../../config/detect_config.txt");

    // 初始化 H.264 解码器
    ctx->codec = avcodec_find_decoder_by_name("h264_rkmpp");

    ctx->codec_ctx = avcodec_alloc_context3(ctx->codec);
    if (!ctx->codec || !ctx->codec_ctx)
    {
        avcodec_free_context(&ctx->codec_ctx);
    }

    // 配置解码器参数
    ctx->codec_ctx->width = ctx->decoder_config.width;
    ctx->codec_ctx->height = ctx->decoder_config.height;
    ctx->codec_ctx->coded_width = ctx->decoder_config.width;
    ctx->codec_ctx->coded_height = ctx->decoder_config.height;
    ctx->codec_ctx->pix_fmt = AV_PIX_FMT_NONE;
    ctx->codec_ctx->codec_id = AV_CODEC_ID_H264;

    // rkmpp 专用参数（通过 AVOption 设置）
    AVDictionary *opts = NULL;
    av_dict_set(&opts, "disable_error", "1", 0); // 容错模式
    av_dict_set(&opts, "fast_parse", "1", 0);    // 快速解析

    // 打开解码器
    if (avcodec_open2(ctx->codec_ctx, ctx->codec, &opts) < 0)
    {
        avcodec_free_context(&ctx->codec_ctx);
    }

    // 初始化格式转换器（NV12 → BGR24）
    ctx->sws_ctx = sws_getContext(ctx->decoder_config.width,
                                  ctx->decoder_config.height,
                                  AV_PIX_FMT_NV12, // 源格式
                                  ctx->decoder_config.width,
                                  ctx->decoder_config.height,
                                  AV_PIX_FMT_BGR24, // 目标格式
                                  SWS_BILINEAR, NULL, NULL, NULL);

    ctx->mat_sws_ctx = sws_getContext(ctx->decoder_config.width,
                                      ctx->decoder_config.height,
                                      AV_PIX_FMT_BGR24, // 输入：BGR 格式（OpenCV 默认）
                                      ctx->decoder_config.width,
                                      ctx->decoder_config.height,
                                      AV_PIX_FMT_YUV420P, // 输出：YUV420P 格式
                                      SWS_BILINEAR, NULL, NULL, NULL);

    return 0;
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
    int thread_id = *(int *)arg;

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

            // ctx->count = 0;
            int ret = process_image_frame_distance(ctx, &frame, x, y, z, &ctx->count);
            if (ret < 0)
            {
                continue;
            }

            for (int i = 0; i < ctx->count; i++)
            {
                ctx->distance[i].timestamp = frame.timestamp;
                ctx->distance[i].xplacement = x[i];
                ctx->distance[i].yplacement = y[i];
            }

            // 推送到输出缓冲区
            if (ctx->output_buffer)
            {
                if (buffer_push(ctx->output_buffer, frame) != 0)
                {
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
    sws_freeContext(ctx->mat_sws_ctx);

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
