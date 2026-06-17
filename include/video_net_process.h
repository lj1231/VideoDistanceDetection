// video_net_process.h
#ifndef VIDEO_NET_PROCESS_H
#define VIDEO_NET_PROCESS_H

#include <stdint.h>
#include <pthread.h>

#include "pipeline_common.h"
#include "video_common.h"
#include "video_config.h"

/*
 * FFmpeg 类型前向依赖：
 * AVCodec / AVCodecContext 来自 libavcodec，SwsContext 来自 libswscale。
 * 该头文件会同时被 .c 和 .cpp 引用，因此 C++ 编译时需要 extern "C" 包裹 FFmpeg C 头文件。
 */
#ifdef __cplusplus
extern "C" {
#endif
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/pixfmt.h>
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_MEASURE_ROIS 32
#define MAX_DISTANCE_RESULTS 100

typedef struct MeasureROI {
    int id;                 // 前端测点编号，例如 P1 -> 1；默认全图测点为 0
    int enabled;            // 1: 启用，0: 禁用
    double norm_x;          // 归一化左上角 x, [0,1]
    double norm_y;          // 归一化左上角 y, [0,1]
    double norm_w;          // 归一化宽度, [0,1]
    double norm_h;          // 归一化高度, [0,1]
} MeasureROI;

typedef struct VideoDistance {
    int64_t id;             // 测点 id
    int64_t timestamp;      // 边缘端处理完成时间，单位 ms，与视频右上角红色时间戳对应
    char time_str[64];      // 边缘端处理完成时间字符串，格式：YYYY-MM-DD HH:MM:SS.mmm
    double pixel_x;         // 椭圆靶标中心的图像像素 x 坐标，用于服务器端 ROI 筛选
    double pixel_y;         // 椭圆靶标中心的图像像素 y 坐标，用于服务器端 ROI 筛选
    double xplacement;      // 靶标中心在相机坐标系下的 X 位置
    double yplacement;      // 靶标中心在相机坐标系下的 Y 位置
    double zplacement;      // 靶标中心在相机坐标系下的 Z 位置
    int valid;              // 1: 有效检测，0: 无效
    char unit[16];          // 单位，如 "m", "mm", "pixel"
} VideoDistance;

typedef struct VideoProcessContext
{
    const AVCodec* codec;
    AVCodecContext* codec_ctx;
    SwsContext* sws_ctx;
    SwsContext* mat_sws_ctx;

    DecoderParamsConfig decoder_config;
    DetectParamsConfig detect_config;

    // 工作线程
    pthread_t worker_threads[8];
    int worker_count;

    PipelineBuffer *input_buffer;
    PipelineBuffer *output_buffer;

    // 统计
    long long processed_frames;
    long long failed_frames;
    pthread_mutex_t stats_mutex;
    int is_opened;

    // v7.5 起 ROI 筛选迁移到服务器端。
    // 以下字段保留兼容旧代码，但边缘端不再依赖 MQTT /roi 配置进行数据筛选。
    MeasureROI rois[MAX_MEASURE_ROIS];
    int roi_count;
    pthread_mutex_t roi_mutex;

    // 当前处理完成帧的统一时间戳。由 image_process.cpp 生成，和右上角红色时间戳一致。
    int64_t frame_timestamp;
    char frame_time_str[64];

    // 每帧检测结果。distance[0..count-1] 对应本帧有效测点结果。
    VideoDistance distance[MAX_DISTANCE_RESULTS];
    volatile int count;
} VideoProcessContext;

// 函数声明
VideoProcessContext* video_process_create(int worker_count);
int video_process_init(VideoProcessContext* ctx);
VideoResult video_process_open(VideoProcessContext* ctx);
VideoResult video_process_close(VideoProcessContext* ctx);
VideoResult video_process_destroy(VideoProcessContext* ctx);

VideoResult video_process_set_buffers(VideoProcessContext* ctx, PipelineBuffer* input, PipelineBuffer* output);

void video_process_set_parameters(VideoProcessContext* ctx, int denoise, int sharpen, int contrast, float contrast_factor);

// 内部函数
void* process_worker_thread(void* arg);

#ifdef __cplusplus
}
#endif

#endif