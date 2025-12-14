// video_net_capture.h
#include "video_net_capture.h"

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

struct VideoNetCaptureContext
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
    fRealDataCallBack callback;
};

// 视频回调函数
void RealPlayHandleFrameGetNew(int32_t lRealHandle, int iDataType, BYTE cFrameType, BYTE cFrameRate, BYTE *pFrameBuf, unsigned int iFrameSize, uint32_t lTimeStamp, void *pUser)
{
    VideoNetCaptureContext *ctx = (VideoNetCaptureContext *)pUser;
    if (iDataType == AUDIO_REQUEST)
    {
        printf("lRealHandle: %d get audio data length: %d frameType: %d\n", lRealHandle, iFrameSize, cFrameType);
        // fwrite(pFrameBuf, iFrameSize, 1, pfile);
    }
    else if (iDataType == VIDEO_REQUEST)
    {
        printf("lRealHandle: %d get video data length: %d frameType: %d frameRate: %d timeStamp: %ld\n", lRealHandle, iFrameSize, cFrameType, cFrameRate, lTimeStamp);

        ImageFrame frame;
        frame.data = pFrameBuf;
        frame.timestamp = lTimeStamp;
        frame.size = iFrameSize;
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
    }
}

//
VideoNetCaptureContext *video_net_capture_create(void)
{
    VideoNetCaptureContext *ctx = (VideoNetCaptureContext *)calloc(1, sizeof(VideoNetCaptureContext));

    if (ctx == NULL)
    {
        return NULL;
    }

    ctx->output_buffer = NULL;
    ctx->video_stream_index = -1;
    ctx->frame_number = 0;
    ctx->is_opened = 0;

    return ctx;
}

int video_net_capture_init(VideoNetCaptureContext *ctx, const VideoCaptureConfig *config)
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

    // 2. 初始化网络配置
    if (!NET_IPC_Init())
    {
        printf("    初始化网络库失败！\n");
    }
    ctx->callback = RealPlayHandleFrameGetNew;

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

VideoResult video_net_capture_destory(VideoNetCaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    video_net_capture_close(ctx);

    if (!NET_IPC_Cleanup())
    {
        // video_log(LOG_LEVEL_ERROR, "NET_IPC_Cleanup error");
        // video_set_log_level(LOG_LEVEL_INFO);
        return VIDEO_ERROR_NET;
    }
    free(ctx);

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_open(VideoNetCaptureContext *ctx)
{
    long lLastErr;

    // 1. 相机登录
    ctx->lLoginID = NET_IPC_Login(ctx->config.pDevIP, ctx->config.iDevPort, ctx->config.pszName, ctx->config.pszPassword); // 调用库中接口前必须登录
    if (ctx->lLoginID == -1)
    {
        lLastErr = NET_IPC_GetLastError();
        // video_log(LOG_LEVEL_ERROR, "NET_IPC_Login error");
        printf("1\n");

        return VIDEO_ERROR_OPEN_FAILED;
    }
    // video_log(LOG_LEVEL_INFO, "NET_IPC_Login ok");

    CGIDevInfo devInfo;
    int ret = NETCGI_GetStreamInfo(devInfo, ctx->config.pDevIP, 1, ctx->config.iDevPort, ctx->config.pszName, ctx->config.pszPassword, 1);
    if (ret == 200)
    {
        printf("%s\n", devInfo.res);
    }
    printf("1\n");
    printf("%s\n", devInfo.res);

    // 2. 设置相机参数
    ctx->config.sRealPlayInfo.iChannel = 0;
    ctx->config.sRealPlayInfo.iAVType = DATA_VIDEO;
    ctx->config.sRealPlayInfo.iEncodeType = VIDEO_MJPEG;
    // ctx->config.sRealPlayInfo.iEncodeType = VIDEO_H264_MAJOR;

    // 3. 开启视频传输
    ctx->lRealHandleMain = NET_IPC_StartRealPlay(ctx->lLoginID, ctx->config.iDevPort, &ctx->config.sRealPlayInfo, ctx->callback, ctx);
    if (!ctx->lRealHandleMain)
    {
        lLastErr = NET_IPC_GetLastError();
        // video_log(LOG_LEVEL_ERROR, "NET_IPC_StartRealPlay error");
        return VIDEO_ERROR_OPEN_FAILED;
    }

    // 4. 设置打开标志位
    ctx->is_opened = 1;

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_close(VideoNetCaptureContext *ctx)
{
    long lLastErr;

    // 1. 停止视频传输
    NET_IPC_StopRealPlay(ctx->lRealHandleMain);

    // 2. 注销相机
    NET_IPC_Logout(ctx->lLoginID);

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
