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

static int capture_start = 0;


static void UNIV_CALLBACK OnRealplayData(uint64_t playHandle, uint8_t dataType, uint8_t* pData, uint32_t dataSize) 
{

    if(dataType == 'I')
    {
        // printf("码流回调：句柄[%" PRIx64 "] 数据类型[%c] 大小[%u]\n", playHandle, dataType, dataSize);

        ImageFrame frame;
        memset(&frame, 0, sizeof(ImageFrame));

        if (dataSize > 0 && pData != NULL) {
            frame.data = (unsigned char*)malloc(dataSize);
            if (frame.data == NULL) { 
                printf("码流回调：malloc frame.data失败，大小[%u]\n", dataSize);
                return; 
            }
            memcpy(frame.data, pData, dataSize);
        } else {
            printf("码流回调：无效数据，pData=NULL或dataSize=0\n");
            return;
        }

        // frame.data = (unsigned char*)pData;
        // frame.timestamp = pData->pts;
        frame.size = dataSize;
        frame.width = 1280;
        frame.height = 720;
        frame.avframe = NULL;
        frame.frame_number = capture_ctx->frame_number;
        capture_ctx->frame_number++;

        if (capture_ctx->output_buffer)
        {
            buffer_push(capture_ctx->output_buffer, frame);
        }
        
        capture_start=1;
    }

    // if(pData!=NULL)
    // {
    //     free(pData);
    // }

    if( capture_start==1&&dataType == 'P')
    {
        // printf("码流回调：句柄[%" PRIx64 "] 数据类型[%c] 大小[%u]\n", playHandle, dataType, dataSize);
        ImageFrame frame;
        memset(&frame, 0, sizeof(ImageFrame));

        if (dataSize > 0 && pData != NULL) {
            frame.data = (unsigned char*)malloc(dataSize);
            if (frame.data == NULL) { 
                printf("码流回调：malloc frame.data失败，大小[%u]\n", dataSize);
                return; 
            }
            memcpy(frame.data, pData, dataSize);
        } else {
            printf("码流回调：无效数据，pData=NULL或dataSize=0\n");
            return;
        }
        // frame.timestamp = pData->pts;
        frame.size = dataSize;
        frame.width = 1280;
        frame.height = 720;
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
}

static void UNIV_CALLBACK OnSnapData(uint64_t snapHandle, uint8_t dataType, UNIV_DEV_SNAP_DATA* pData, uint32_t dataSize) {
    // printf("抓图回调：句柄[%" PRIx64 "] 宽[%hd] 高[%hd] 大小[%u] pts[%" PRIu64 "]\n", snapHandle, pData->width, pData->height, pData->dataSize, pData->pts);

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
    if (capture_ctx->output_buffer){
        buffer_push(capture_ctx->output_buffer, frame);
    }
}


//
VideoNetCaptureContext *video_net_capture_create(void)
{
    VideoNetCaptureContext *ctx = (VideoNetCaptureContext *)calloc(1, sizeof(VideoNetCaptureContext));
    capture_ctx=ctx;

    if (ctx == NULL){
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
    printf("SDK Init retCode [%d]\n", ret);
    UNIV_SDK_SetLogLevel(2);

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
    if (!ctx){
        return;
    }

    ctx->output_buffer = buffer;
    return;
}



VideoResult video_net_capture_open(VideoNetCaptureContext *ctx)
{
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

    int mode = 1;
    if(mode == 0)
    {
        // 获取配置
        UNIV_DEV_SNAP_PARAM snap_cfg;
        memset(&snap_cfg, 0, sizeof(snap_cfg));
        ret = UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_SNAP, &snap_cfg, sizeof(snap_cfg));
        printf("抓图配置:\n获取配置[%d]\n", ret);

        // 设置配置
        snap_cfg.fps = ctx->config.frame_rate;
        snap_cfg.resolution.width = ctx->config.width;
        snap_cfg.resolution.height = ctx->config.height;
        snap_cfg.quality = 60;
        ret = UNIV_DEV_SetConfig(ctx->userID, UNIV_CFG_SNAP, &snap_cfg, sizeof(snap_cfg));
        printf("设置配置[%d]\n", ret);

        // 开始抓图
        ret = UNIV_DEV_StartSnap(ctx->userID, 0, (UNIV_RealDataCallBack)OnSnapData, &ctx->snapHandle);
    }else if(mode == 1 )
    {
        int32_t ret = UNIV_DEV_RealPlay(ctx->userID, 0, MAIN, (UNIV_RealDataCallBack)OnRealplayData, &ctx->playHandle);
        printf("预览码流[%d] 句柄[%" PRIx64 "]\n", ret, ctx->playHandle);

        UNIV_DEV_VIDEO_ENC_PARAM video_cfg = {0};
        if (!UNIV_DEV_GetConfig(ctx->userID, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg))) {
            printf("height[%d]\n", video_cfg.resolution.height);
            printf("width[%d]\n", video_cfg.resolution.width);
            printf("videoEncType[%d]\n", video_cfg.videoEncType);
            printf("videoFrameRate[%d]\n", video_cfg.videoFrameRate);
            printf("streamSmooth[%d]\n", video_cfg.streamSmooth);
            printf("intervalFrameI[%d]\n", video_cfg.intervalFrameI);
        }

        video_cfg.resolution.width=1280;
        video_cfg.resolution.height=720;
        video_cfg.videoEncType = 0;
        video_cfg.videoFrameRate = 30;
        video_cfg.streamSmooth = 90;
        video_cfg.intervalFrameI=1;
        if (!UNIV_DEV_SetConfig(ctx->userID, UNIV_CFG_VIDEO_ENCODE, &video_cfg, sizeof(video_cfg))) {
            printf("height[%d]\n", video_cfg.resolution.height);
            printf("width[%d]\n", video_cfg.resolution.width);
            printf("videoEncType[%d]\n", video_cfg.videoEncType);
            printf("videoFrameRate[%d]\n", video_cfg.videoFrameRate);
        }     

    }

    // 4. 设置打开标志位
    ctx->is_opened = 1;

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_close(VideoNetCaptureContext *ctx)
{
    int32_t ret;

    // 1. 停止视频传输
    ret = UNIV_DEV_StopRealPlay(ctx->playHandle);
    printf("StopRealPlay retCode[%d]\n", ret);


    // ret = UNIV_DEV_StopSnap(ctx->snapHandle);
    // printf("StopSnap retCode[%d]\n", ret);

    // 2. 注销相机
    ret = UNIV_DEV_Logout(ctx->userID);
    printf("Logout retCode [%d]\n", ret);

    // avcodec_free_context(&ctx->codec_ctx);

    ctx->is_opened = 0;

    return VIDEO_SUCCESS;
}

VideoResult video_net_capture_destory(VideoNetCaptureContext *ctx)
{
    if (ctx == NULL){
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // if(ctx->is_opened==0)
    // {
    //     return VIDEO_SUCCESS;
    // }

    video_net_capture_close(ctx);

    UNIV_SDK_Cleanup();
    printf("SDK CleanUp\n");

    capture_ctx = NULL;
    free(ctx);

    return VIDEO_SUCCESS;
}

//
int video_net_capture_is_open(VideoNetCaptureContext *ctx)
{
    if (!ctx){
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return ctx->is_opened;
}
