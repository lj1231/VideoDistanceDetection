// video_net_capture.h
#include "video_net_capture.h"
#include <opencv2/opencv.hpp>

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

#define UNIV_CALLBACK
#include <unistd.h>
#define msleep(x) usleep((x) * 1000)

struct VideoNetCaptureContext *capture_ctx = NULL;

static int capture_start = 0;

static inline uint64_t mono_time_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

static void UNIV_CALLBACK OnRealplayData(uint64_t playHandle,
                                         uint8_t dataType,
                                         uint8_t *pData,
                                         uint32_t dataSize)
{
    int current_qlen = capture_ctx->output_buffer->count; // ※注：请替换为你实际获取队列长度的变量或函数
    if (current_qlen > 30) 
    {
        // 打印一个警告（可选，可以限制打印频率防刷屏）
        printf("[WARN] 缓冲区堆积(%d 帧), 触发丢帧保护!\n", current_qlen);
        return; // 直接返回，不 malloc，不进队列！
    }



    if (dataType == 'I')
    {
        ImageFrame frame;
        memset(&frame, 0, sizeof(ImageFrame));

        if (dataSize > 0 && pData != NULL)
        {
            frame.data = (unsigned char *)malloc(dataSize);
            if (frame.data == NULL)
            {
                return;
            }
            memcpy(frame.data, pData, dataSize);
        }
        else
        {
            return;
        }

        frame.timestamp = mono_time_us();
        frame.size = dataSize;
        frame.width = capture_ctx->video_config.width;
        frame.height = capture_ctx->video_config.height;
        frame.avframe = NULL;
        frame.frame_number = capture_ctx->frame_number;
        capture_ctx->frame_number++;

        if (capture_ctx->output_buffer)
        {
            buffer_push(capture_ctx->output_buffer, frame);
        }

        capture_start = 1;
    }

    if (capture_start && dataType == 'P')
    {
        ImageFrame frame;
        memset(&frame, 0, sizeof(ImageFrame));

        if (dataSize > 0 && pData != NULL)
        {
            frame.data = (unsigned char *)malloc(dataSize);
            if (frame.data == NULL)
            {
                return;
            }
            memcpy(frame.data, pData, dataSize);
        }
        else
        {
            return;
        }

        frame.timestamp = mono_time_us();
        frame.size = dataSize;
        frame.width = capture_ctx->video_config.width;
        frame.height = capture_ctx->video_config.height;
        frame.avframe = NULL;
        frame.frame_number = capture_ctx->frame_number;
        capture_ctx->frame_number++;

        if (capture_ctx->output_buffer)
        {
            buffer_push(capture_ctx->output_buffer, frame);
        }
    }
}

//
VideoNetCaptureContext *video_net_capture_create(void)
{
    VideoNetCaptureContext *ctx = (VideoNetCaptureContext *)calloc(1, sizeof(VideoNetCaptureContext));
    capture_ctx = ctx;

    if (ctx == NULL)
    {
        return NULL;
    }

    ctx->output_buffer = NULL;
    ctx->frame_number = 0;
    ctx->is_opened = 0;

    return ctx;
}

int video_net_capture_init(VideoNetCaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 1. 检查配置
    ctx->camera_config = camera_params_config_load("../../../config/camera_config.txt");
    ctx->video_config = video_params_config_load("../../../config/video_config.txt");

    // 2. 初始化网络配置
    printf("SDK Version [%s]\n", UNIV_SDK_GetVersion());
    int32_t ret = UNIV_SDK_Init();
    printf("SDK Init retCode [%d]\n", ret);
    UNIV_SDK_SetLogLevel(2);

    memset(&ctx->dev, 0, sizeof(ctx->dev));
    ctx->dev.port = ctx->camera_config.port;
    strncpy(ctx->dev.ip, ctx->camera_config.ip, sizeof(ctx->dev.ip));
    strncpy(ctx->dev.username, ctx->camera_config.username, sizeof(ctx->dev.username));
    strncpy(ctx->dev.password, ctx->camera_config.password, sizeof(ctx->dev.password));

    return VIDEO_SUCCESS;
}

// 设置输出缓冲区
void capture_set_output_buffer(VideoNetCaptureContext *ctx, PipelineBuffer *buffer)
{
    if (!ctx)
    {
        return;
    }

    ctx->output_buffer = buffer;
    return;
}

VideoResult video_net_capture_open(VideoNetCaptureContext *ctx)
{
    int32_t ret;

    // 1. camera login
    ret = UNIV_DEV_Login(&ctx->dev, &ctx->userID);
    printf("Login retCode [%d]\n", ret);

    UNIV_DEV_DEVICE_INFO_PARAM device_cfg = {0};
    if (!UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_DEVICE_INFO, &device_cfg, sizeof(device_cfg)))
    {
        printf("设备名称[%s]\n", device_cfg.deviceName);
        printf("设备型号[%s]\n", device_cfg.deviceModel);
        printf("设备序列号[%s]\n", device_cfg.serialNumber);
        printf("设备版本[%s]\n", device_cfg.deviceVersion);
        printf("云台版本[%s]\n", device_cfg.mcuVersion);
        printf("编译日期[%s]\n", device_cfg.buildTime);
        printf("启动时间[%s]\n", device_cfg.startTime);
    }

    ret = UNIV_DEV_RealPlay(ctx->userID, 0, MAIN, (UNIV_RealDataCallBack)OnRealplayData, &ctx->playHandle);

    UNIV_DEV_VIDEO_ENC_PARAM video_cfg = {0};
    video_cfg.stream = ctx->video_config.stream;
    video_cfg.streamType = ctx->video_config.streamType;
    video_cfg.videoEncType = ctx->video_config.videoEncType;
    video_cfg.videoEncH264Complexity = ctx->video_config.videoEncH264Complexity;
    video_cfg.enableSvc = ctx->video_config.enableSvc;
    video_cfg.videoEncH265Complexity = ctx->video_config.videoEncH265Complexity;
    video_cfg.resolution.width = ctx->video_config.width;
    video_cfg.resolution.height = ctx->video_config.height;
    video_cfg.videoFrameRate = ctx->video_config.videoFrameRate;
    video_cfg.intervalFrameI = ctx->video_config.intervalFrameI;
    video_cfg.videoBitrate = ctx->video_config.videoBitrate;
    video_cfg.bitrateType = ctx->video_config.bitrateType;
    video_cfg.picQuality = ctx->video_config.picQuality;
    video_cfg.streamSmooth = ctx->video_config.streamSmooth;

    if (!UNIV_DEV_SetConfig(ctx->userID, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg)))
    {
        printf("height[%d]\n", video_cfg.resolution.height);
        printf("width[%d]\n", video_cfg.resolution.width);
        printf("videoEncType[%d]\n", video_cfg.videoEncType);
        printf("videoFrameRate[%d]\n", video_cfg.videoFrameRate);
    }

    ctx->is_opened = 1;

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_close(VideoNetCaptureContext *ctx)
{
    int32_t ret;

    // 1. 停止视频传输
    ret = UNIV_DEV_StopRealPlay(ctx->playHandle);
    printf("StopRealPlay retCode[%d]\n", ret);

    // 2. 注销相机
    ret = UNIV_DEV_Logout(ctx->userID);
    printf("Logout retCode [%d]\n", ret);

    ctx->is_opened = 0;

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_destory(VideoNetCaptureContext *ctx)
{
    if (ctx == NULL)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    video_net_capture_close(ctx);
    UNIV_SDK_Cleanup();
    printf("SDK CleanUp \n");

    capture_ctx = NULL;
    free(ctx);

    return VIDEO_SUCCESS;
}

//
int video_net_capture_is_open(VideoNetCaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return ctx->is_opened;
}
