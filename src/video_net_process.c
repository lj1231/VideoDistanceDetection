// video_process.h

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
            // 处理图像帧
            // process_image_frame_uni(ctx, &frame);
            
            process_image_frame_distance(ctx, &frame, &ctx->distance.displacement);
            ctx->distance.timestamp = get_current_timestamp_ms();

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

    // 销毁多线程
    for (int i = 0; i < ctx->worker_count; i++)
    {
        pthread_join(ctx->worker_threads[i], NULL);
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
