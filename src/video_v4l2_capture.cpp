// video_v4l2_capture.h
#include "video_v4l2_capture.h"
#include "v4l2_capture.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
// #include <libavdevice/avdevice.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>
}

#define AUDIO_REQUEST 4
#define VIDEO_REQUEST 6

struct VideoV4l2CaptureContext
{
    AVFormatContext *format_ctx;
    AVCodecContext *codec_ctx;
    AVStream *video_stream;

    int video_stream_index;
    long lLoginID;
    long lRealHandleMain;
    int is_opened;
    int frame_number;

    VideoCaptureConfig config;
    PipelineBuffer *output_buffer;

    // 工作线程
    pthread_t worker_threads[8]; // 最多8个处理线程
    int worker_count;

    int fd;
    v4l2_device_t *camera;
};

//
VideoV4l2CaptureContext *video_v4l2_capture_create(void)
{
    VideoV4l2CaptureContext *ctx = (VideoV4l2CaptureContext *)calloc(1, sizeof(VideoV4l2CaptureContext));

    if (ctx == NULL)
    {
        return NULL;
    }

    ctx->output_buffer = NULL;
    ctx->video_stream_index = -1;
    ctx->frame_number = 0;
    ctx->is_opened = 0;
    ctx->worker_count = 1;

    return ctx;
}

int video_v4l2_capture_init(VideoV4l2CaptureContext *ctx, const VideoCaptureConfig *config)
{
    if (!ctx || !config)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 1. 检查配置
    VideoResult ret = video_validate_capture_config(config);
    if (ret != VIDEO_SUCCESS)
    {
        return ret;
    }
    memcpy(&ctx->config, config, sizeof(VideoCaptureConfig));

    return VIDEO_SUCCESS;
}

// 设置输出缓冲区
void capture_set_output_buffer(VideoV4l2CaptureContext *ctx, PipelineBuffer *buffer)
{
    if (!ctx)
    {
        return;
    }

    ctx->output_buffer = buffer;
    return;
}

VideoResult video_v4l2_capture_destory(VideoV4l2CaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    video_v4l2_capture_close(ctx);
    free(ctx);

    return VIDEO_SUCCESS;
}

// 处理工作线程
void *capture_worker_thread(void *arg)
{
    VideoV4l2CaptureContext *ctx = (VideoV4l2CaptureContext *)arg;
    int thread_id = *(int *)arg; // 简化处理，实际应该传递线程ID

    printf("Capture worker thread %d started\n", thread_id);

    while (ctx->is_opened)
    {
        void *frame_data;
        size_t frame_size;

        if (v4l2_capture_frame(ctx->camera, &frame_data, &frame_size, 1000) == 0)
        {
            // printf("采集到帧 %d, 大小: %zu 字节\n", ctx->frame_number, frame_size);
            // 这里可以处理帧数据，如显示、编码等
        }
        else
        {
            fprintf(stderr, "采集帧失败\n");
            break;
        }

        ImageFrame frame;
        frame.data = (unsigned char*)frame_data;
        frame.size = frame_size;
        frame.width = 2592;
        frame.height = 1944;
        frame.avframe = NULL;
        frame.frame_number = ctx->frame_number;
        ctx->frame_number++;

        // 推送到输出缓冲区
        if (ctx->output_buffer)
        {
            // printf("%d\n", ctx->output_buffer->count);
            buffer_push(ctx->output_buffer, frame);
        }

        usleep(1000);
        // sleep(1);
    }

    printf("Capture worker thread %d stopped\n", thread_id);
    return NULL;
}

VideoResult video_v4l2_capture_open(VideoV4l2CaptureContext *ctx)
{
    const char *device = "/dev/video0";
    int width = 800;
    int height = 600;
    unsigned int format = V4L2_PIX_FMT_MJPEG; // 或 V4L2_PIX_FMT_YUYV

    // 初始化设备
    ctx->camera = v4l2_init(device, width, height, format);
    if (!ctx->camera)
    {
        fprintf(stderr, "初始化摄像头失败\n");
        return VIDEO_ERROR_OPEN_FAILED;
    }

    // 开始采集
    if (v4l2_start_capturing(ctx->camera) == -1)
    {
        fprintf(stderr, "开始采集失败\n");
        v4l2_cleanup(ctx->camera);
        return VIDEO_ERROR_OPEN_FAILED;
    }

    // 创建工作线程
    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (pthread_create(&ctx->worker_threads[i], NULL, capture_worker_thread, ctx) != 0)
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
    printf("Encoder module started with %d worker threads\n", ctx->worker_count);

    // 4. 设置打开标志位
    ctx->is_opened = 1;

    return VIDEO_SUCCESS;
}

VideoResult video_v4l2_capture_close(VideoV4l2CaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 停止采集并清理资源
    v4l2_stop_capturing(ctx->camera);
    v4l2_cleanup(ctx->camera);

    ctx->is_opened = 0;

    return VIDEO_SUCCESS;
}

//
int video_v4l2_capture_is_open(VideoV4l2CaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return ctx->is_opened;
}
