#include "video_net_process.h"
#include "image_process.h"

#include <sys/time.h>
#include <unistd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define _POSIX_C_SOURCE 199309L
#include <time.h>


static uint64_t latency_mono_time_us_c(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

static double latency_us_to_ms(uint64_t us)
{
    return (double)us / 1000.0;
}

static uint64_t latency_elapsed_us(uint64_t begin_us, uint64_t end_us)
{
    return (end_us >= begin_us) ? (end_us - begin_us) : 0;
}

VideoProcessContext *video_process_create(int worker_count)
{
    VideoProcessContext *ctx = (VideoProcessContext *)calloc(1, sizeof(VideoProcessContext));

    if (ctx == NULL)
    {
        return NULL;
    }

    if (worker_count <= 0)
    {
        worker_count = 1;
    }
    if (worker_count > 8)
    {
        worker_count = 8;
    }

    ctx->worker_count = worker_count;
    ctx->input_buffer = NULL;
    ctx->output_buffer = NULL;
    ctx->is_opened = 0;
    ctx->roi_count = 0;
    ctx->count = 0;

    pthread_mutex_init(&ctx->stats_mutex, NULL);
    pthread_mutex_init(&ctx->roi_mutex, NULL);

    memset(ctx->distance, 0, sizeof(ctx->distance));
    memset(ctx->rois, 0, sizeof(ctx->rois));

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
        return VIDEO_ERROR_ALLOC_FAILED;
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
        if (opts)
        {
            av_dict_free(&opts);
        }
        return VIDEO_ERROR_OPEN_FAILED;
    }
    if (opts)
    {
        av_dict_free(&opts);
    }

    // 初始化格式转换器（NV12 → BGR24）
    ctx->sws_ctx = sws_getContext(ctx->decoder_config.width,
                                  ctx->decoder_config.height,
                                  AV_PIX_FMT_NV12,
                                  ctx->decoder_config.width,
                                  ctx->decoder_config.height,
                                  AV_PIX_FMT_BGR24,
                                  SWS_BILINEAR, NULL, NULL, NULL);

    ctx->mat_sws_ctx = sws_getContext(ctx->decoder_config.width,
                                      ctx->decoder_config.height,
                                      AV_PIX_FMT_BGR24,
                                      ctx->decoder_config.width,
                                      ctx->decoder_config.height,
                                      AV_PIX_FMT_YUV420P,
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

    pthread_mutex_destroy(&ctx->stats_mutex);
    pthread_mutex_destroy(&ctx->roi_mutex);

    free(ctx);

    return VIDEO_SUCCESS;
}

// 处理工作线程
void *process_worker_thread(void *arg)
{
    VideoProcessContext *ctx = (VideoProcessContext *)arg;

    printf("Process worker thread started\n");

    while (ctx->is_opened)
    {
        ImageFrame frame;
        memset(&frame, 0, sizeof(ImageFrame));

        // 阻塞等待至少一帧。关闭时 buffer_abort() 会唤醒这里并返回失败。
        if (buffer_pop(ctx->input_buffer, &frame) != 0)
        {
            if (!ctx->is_opened)
            {
                break;
            }
            usleep(1000);
            continue;
        }

        // 实时策略：如果输入队列里还有积压帧，丢掉旧帧，只保留最新帧。
        // 这样处理线程不会追历史帧，画面动作不会越积越慢。
        ImageFrame latest = frame;
        ImageFrame old_frame;
        memset(&old_frame, 0, sizeof(ImageFrame));
        int dropped_input = 0;
        while (buffer_try_pop(ctx->input_buffer, &old_frame) == 0)
        {
            image_frame_release(&latest);
            latest = old_frame;
            memset(&old_frame, 0, sizeof(ImageFrame));
            dropped_input++;
        }
        if (dropped_input > 0)
        {
            static int log_drop_count = 0;
            if ((++log_drop_count % 30) == 1)
            {
                printf("[process] dropped %d old input frames, use latest frame_number=%d\n",
                       dropped_input, latest.frame_number);
            }
        }
        frame = latest;

        uint64_t t_process_begin = latency_mono_time_us_c();
        double cap_age_before_process_ms = frame.timestamp > 0
            ? latency_us_to_ms(latency_elapsed_us(frame.timestamp, t_process_begin))
            : -1.0;
        int input_q_after_drain = ctx->input_buffer ? buffer_get_count(ctx->input_buffer) : -1;

        double x[MAX_DISTANCE_RESULTS] = {0};
        double y[MAX_DISTANCE_RESULTS] = {0};
        double z[MAX_DISTANCE_RESULTS] = {0};

        int ret = process_image_frame_distance(ctx, &frame, x, y, z, &ctx->count);
        uint64_t t_process_end = latency_mono_time_us_c();
        double process_ms = latency_us_to_ms(latency_elapsed_us(t_process_begin, t_process_end));
        double cap_age_after_process_ms = frame.timestamp > 0
            ? latency_us_to_ms(latency_elapsed_us(frame.timestamp, t_process_end))
            : -1.0;

        if (ret < 0)
        {
            static int process_fail_log_count = 0;
            if ((++process_fail_log_count % 20) == 1)
            {
                printf("[LAT][process][fail] fn=%d dropped=%d in_q_after_drain=%d cap_age_before=%.2fms process=%.2fms ret=%d\n",
                       frame.frame_number,
                       dropped_input,
                       input_q_after_drain,
                       cap_age_before_process_ms,
                       process_ms,
                       ret);
                fflush(stdout);
            }
            image_frame_release(&frame);
            continue;
        }

        if (ctx->count > MAX_DISTANCE_RESULTS)
        {
            ctx->count = MAX_DISTANCE_RESULTS;
        }

        for (int i = 0; i < ctx->count; i++)
        {
            ctx->distance[i].timestamp = frame.timestamp;
            ctx->distance[i].xplacement = x[i];
            ctx->distance[i].yplacement = y[i];
            ctx->distance[i].zplacement = z[i];
            ctx->distance[i].valid = 1;
            if (ctx->distance[i].unit[0] == '\0')
            {
                snprintf(ctx->distance[i].unit, sizeof(ctx->distance[i].unit), "m");
            }
        }

        // 推送到编码队列。队列满则直接丢弃当前处理结果，禁止阻塞处理线程。
        int push_ok = 0;
        int output_q_before_push = ctx->output_buffer ? buffer_get_count(ctx->output_buffer) : -1;
        uint64_t t_push_begin = latency_mono_time_us_c();

        if (ctx->output_buffer)
        {
            if (buffer_try_push(ctx->output_buffer, frame) != 0)
            {
                image_frame_release(&frame);
                pthread_mutex_lock(&ctx->stats_mutex);
                ctx->failed_frames++;
                pthread_mutex_unlock(&ctx->stats_mutex);
            }
            else
            {
                push_ok = 1;
                pthread_mutex_lock(&ctx->stats_mutex);
                ctx->processed_frames++;
                pthread_mutex_unlock(&ctx->stats_mutex);
            }
        }
        else
        {
            image_frame_release(&frame);
        }

        uint64_t t_push_end = latency_mono_time_us_c();
        int output_q_after_push = ctx->output_buffer ? buffer_get_count(ctx->output_buffer) : -1;
        double push_ms = latency_us_to_ms(latency_elapsed_us(t_push_begin, t_push_end));
        double cap_age_after_push_ms = frame.timestamp > 0
            ? latency_us_to_ms(latency_elapsed_us(frame.timestamp, t_push_end))
            : -1.0;

        static int process_latency_log_count = 0;
        process_latency_log_count++;
        if ((process_latency_log_count % 50) == 0 ||
            dropped_input > 1 ||
            process_ms > 120.0 ||
            cap_age_after_push_ms > 500.0 ||
            !push_ok)
        {
            printf("[LAT][process] fn=%d dropped=%d in_q_after_drain=%d out_q_before=%d out_q_after=%d "
                   "cap_age_before=%.2fms cap_age_after_process=%.2fms cap_age_after_push=%.2fms "
                   "process=%.2fms push=%.2fms push_ok=%d count=%d\n",
                   frame.frame_number,
                   dropped_input,
                   input_q_after_drain,
                   output_q_before_push,
                   output_q_after_push,
                   cap_age_before_process_ms,
                   cap_age_after_process_ms,
                   cap_age_after_push_ms,
                   process_ms,
                   push_ms,
                   push_ok,
                   ctx->count);
            fflush(stdout);
        }
    }

    printf("Process worker thread stopped\n");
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

    buffer_clear_abort(ctx->input_buffer);
    if (ctx->output_buffer)
    {
        buffer_clear_abort(ctx->output_buffer);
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

    if (ctx->input_buffer)
    {
        buffer_abort(ctx->input_buffer);
    }
    if (ctx->output_buffer)
    {
        buffer_abort(ctx->output_buffer);
    }

    // 销毁多线程
    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (ctx->worker_threads[i])
        {
            pthread_join(ctx->worker_threads[i], NULL);
            ctx->worker_threads[i] = 0;
        }
    }

    if (ctx->codec_ctx)
    {
        avcodec_free_context(&ctx->codec_ctx);
        ctx->codec_ctx = NULL;
    }
    if (ctx->sws_ctx)
    {
        sws_freeContext(ctx->sws_ctx);
        ctx->sws_ctx = NULL;
    }
    if (ctx->mat_sws_ctx)
    {
        sws_freeContext(ctx->mat_sws_ctx);
        ctx->mat_sws_ctx = NULL;
    }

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

void video_process_set_parameters(VideoProcessContext* ctx, int denoise, int sharpen, int contrast, float contrast_factor)
{
    (void)ctx;
    (void)denoise;
    (void)sharpen;
    (void)contrast;
    (void)contrast_factor;
}
