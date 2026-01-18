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

#if _WIN32 || WIN32
#define UNIV_CALLBACK __stdcall
#include <windows.h>
#define msleep(x) Sleep(x)
#else
#define UNIV_CALLBACK
#include <unistd.h>
#define msleep(x) usleep((x) * 1000)
#endif

// struct VideoNetCaptureContext
// {
//     AVFormatContext *format_ctx;
//     AVCodecContext *codec_ctx;
//     AVStream *video_stream;

//     int video_stream_index;
//     long lLoginID;
//     long lRealHandleMain;
//     int is_opened;

//     int frame_number;

//     VideoCaptureConfig config;
//     PipelineBuffer *output_buffer;
//     // fRealDataCallBack callback;

//     UNIV_DEV_LOGIN_PARAM dev;
//     uint64_t userID = 0;

//     uint64_t playHandle;
//     uint64_t snapHandle;

// };

struct VideoNetCaptureContext* capture_ctx = NULL;


// 视频回调函数
// void RealPlayHandleFrameGetNew(int32_t lRealHandle, int iDataType, BYTE cFrameType, BYTE cFrameRate, BYTE *pFrameBuf, unsigned int iFrameSize, uint32_t lTimeStamp, void *pUser)
// {
//     VideoNetCaptureContext *ctx = (VideoNetCaptureContext *)pUser;
//     if (iDataType == AUDIO_REQUEST)
//     {
//         printf("lRealHandle: %d get audio data length: %d frameType: %d\n", lRealHandle, iFrameSize, cFrameType);
//         // fwrite(pFrameBuf, iFrameSize, 1, pfile);
//     }
//     else if (iDataType == VIDEO_REQUEST)
//     {
//         printf("lRealHandle: %d get video data length: %d frameType: %d frameRate: %d timeStamp: %ld\n", lRealHandle, iFrameSize, cFrameType, cFrameRate, lTimeStamp);

//         ImageFrame frame;
//         frame.data = pFrameBuf;
//         frame.timestamp = lTimeStamp;
//         frame.size = iFrameSize;
//         frame.width = 2592;
//         frame.height = 1944;
//         frame.avframe = NULL;
//         frame.frame_number = ctx->frame_number;
//         ctx->frame_number++;

//         // 推送到输出缓冲区
//         if (ctx->output_buffer)
//         {
//             // printf("%d\n", ctx->output_buffer->count);
//             buffer_push(ctx->output_buffer, frame);
//         }
//     }
// }



static void UNIV_CALLBACK OnException(uint32_t event, uint64_t userID) {
    switch (event) {
    case EXCEPTION_KEEP_ALIVE: { // 保活失败，设备断开连接
        printf("userid[%" PRIx64 "] keepalive failed, need relogin\n", userID);
    } break;
    case EXCEPTION_SESSION_CLOSE: { // 会话断开连接
        printf("session[%" PRIx64 "] closed\n", userID);
    } break;
    default:
        break;
    }
}

static void UNIV_CALLBACK OnRealplayData(uint64_t playHandle, uint8_t dataType, uint8_t* pData, uint32_t dataSize) 
{
    printf("码流回调：句柄[%" PRIx64 "] 数据类型[%c] 大小[%u]\n", playHandle, dataType, dataSize);
    // static FILE* fp;
    // if (!fp) {
    //     fp = fopen("record.h264", "wb+");
    // }
    // if (fp) {
    //     fwrite(pData, dataSize, 1, fp);
    // } else {
    //     sprintf((char*)stderr, "create file failed!!!\n");
    // }

    if(dataType == 'P')
    {
        printf("image\n");
    }
}

static void UNIV_CALLBACK OnSnapData(uint64_t snapHandle, uint8_t dataType, UNIV_DEV_SNAP_DATA* pData, uint32_t dataSize) {
    printf("抓图回调：句柄[%" PRIx64 "] 宽[%hd] 高[%hd] 大小[%u] pts[%" PRIu64 "]\n", snapHandle, pData->width, pData->height, pData->dataSize, pData->pts);
    // static int cnt = 0;
    // char name[100];
    // snprintf(name, sizeof(name), "%d_%d.jpg", dataType, cnt++);
    // write_file(name, pData->data, pData->dataSize);

    ImageFrame frame;
    frame.data = (unsigned char*)pData->data;
    frame.timestamp = pData->pts;
    frame.size = pData->dataSize;
    frame.width = pData->width;
    frame.height = pData->height;
    frame.avframe = NULL;
    frame.frame_number = capture_ctx->frame_number;
    capture_ctx->frame_number++;

    // 推送到输出缓冲区
    if (capture_ctx->output_buffer)
    {
        // printf("%d\n", ctx->output_buffer->count);
        buffer_push(capture_ctx->output_buffer, frame);
    }

}


//
VideoNetCaptureContext *video_net_capture_create(void)
{
    VideoNetCaptureContext *ctx = (VideoNetCaptureContext *)calloc(1, sizeof(VideoNetCaptureContext));
    capture_ctx=ctx;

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
    VideoResult result = video_validate_capture_config(config);
    if (result != VIDEO_SUCCESS)
    {
        return result;
    }
    memcpy(&ctx->config, config, sizeof(VideoCaptureConfig));

    // 2. 初始化网络配置
    printf("SDK Version [%s]\n", UNIV_SDK_GetVersion());
    int32_t ret = UNIV_SDK_Init();
    UNIV_SDK_SetLogLevel(2);

    printf("SDK Init retCode [%d]\n", ret);

    // if (!UNIV_SDK_Init())
    // {
    //     printf(" 初始化网络库失败！\n");
    // }
    // ctx->callback = RealPlayHandleFrameGetNew;

    memset(&ctx->dev, 0, sizeof(ctx->dev));
    strncpy(ctx->dev.ip, ctx->config.ip, sizeof(ctx->dev.ip));
    ctx->dev.port = 80;
    strncpy(ctx->dev.username, ctx->config.username, sizeof(ctx->dev.username));
    strncpy(ctx->dev.password, ctx->config.password, sizeof(ctx->dev.password));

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
    long lLastErr;

    int32_t ret;

    // 1. 相机登录
    ret = UNIV_DEV_Login(&ctx->dev, &ctx->userID);
    printf("Login retCode [%d]\n", ret);

    UNIV_DEV_DEVICE_INFO_PARAM cfg = {0};
    if (!UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_DEVICE_INFO, &cfg, sizeof(cfg))) {
        printf("设备名称[%s]\n", cfg.deviceName);
        printf("设备型号[%s]\n", cfg.deviceModel);
        printf("设备序列号[%s]\n", cfg.serialNumber);
        printf("设备版本[%s]\n", cfg.deviceVersion);
        printf("云台版本[%s]\n", cfg.mcuVersion);
        printf("编译日期[%s]\n", cfg.buildTime);
        printf("启动时间[%s]\n", cfg.startTime);
    }

    // UNIV_DEV_VIDEO_ENC_PARAM video_cfg = {0};
    // if (!UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg))) {
    //     printf("视频编码类型[%d]\n", video_cfg.videoEncType);
    // }
    // video_cfg.videoEncType = 2;
    // printf("视频编码类型[%d]\n", video_cfg.videoEncType);

    // ret = UNIV_DEV_SetConfig(ctx->userID, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg));
    // printf("ret=%d\n", ret);

    // if (!UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg))) {
    //     printf("视频编码类型[%d]\n", video_cfg.videoEncType);
    // }
    
    // // uint64_t playHandle;
    // ret = UNIV_DEV_RealPlay(ctx->userID, 0, MAIN, (UNIV_RealDataCallBack)OnRealplayData, &ctx->playHandle);
    // printf("预览码流[%d] 句柄[%" PRIx64 "]\n", ret, ctx->playHandle);
    // if (!ret) {
    //     while ('q' != getchar())
    //         ;
    //     ret = UNIV_DEV_StopRealPlay(ctx->playHandle);
    //     printf("StopRealPlay retCode[%d]\n", ret);
    //     return VIDEO_ERROR_OPEN_FAILED;
    // }

    UNIV_DEV_SNAP_PARAM snap_cfg;
    memset(&snap_cfg, 0, sizeof(snap_cfg));
    
    // 获取配置
    ret = UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_SNAP, &snap_cfg, sizeof(snap_cfg));
    printf("抓图配置:\n获取配置[%d]\n", ret);

    // 设置配置
    snap_cfg.fps = 30;
    snap_cfg.resolution.width = 1920;
    snap_cfg.resolution.height = 1080;
    snap_cfg.quality = 60;
    ret = UNIV_DEV_SetConfig(ctx->userID, UNIV_CFG_SNAP, &snap_cfg, sizeof(snap_cfg));
    printf("设置配置[%d]\n", ret);

    // 开始抓图
    // ret = UNIV_DEV_RealPlay(ctx->userID, 0, MAIN, (UNIV_RealDataCallBack)OnRealplayData, &ctx->playHandle);

    ret = UNIV_DEV_StartSnap(ctx->userID, 0, (UNIV_RealDataCallBack)OnSnapData, &ctx->snapHandle);

    // 4. 设置打开标志位
    ctx->is_opened = 1;

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_close(VideoNetCaptureContext *ctx)
{
    long lLastErr;
    int32_t ret;

    // 1. 停止视频传输
    // ret = UNIV_DEV_StopRealPlay(ctx->playHandle);
    // printf("StopRealPlay retCode[%d]\n", ret);

    ret = UNIV_DEV_StopSnap(ctx->snapHandle);
    printf("StopSnap retCode[%d]\n", ret);


    // 2. 注销相机
    // NET_IPC_Logout(ctx->lLoginID);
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

    // if(ctx->is_opened==0)
    // {
    //     return VIDEO_SUCCESS;
    // }

    video_net_capture_close(ctx);

    // if (!NET_IPC_Cleanup())
    // {
    //     // video_log(LOG_LEVEL_ERROR, "NET_IPC_Cleanup error");
    //     // video_set_log_level(LOG_LEVEL_INFO);
    //     return VIDEO_ERROR_NET;
    // }

    UNIV_SDK_Cleanup();
    printf("SDK CleanUp\n");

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
