// video_process.h
#ifndef VIDEO_NET_PROCESS_H
#define VIDEO_NET_PROCESS_H

#include "pipeline_common.h"
#include "video_common.h"
#include "video_config.h"

typedef struct VideoDistance {
    int64_t id;
    int64_t timestamp;      // 时间戳（毫秒）
    double xplacement;      // X轴位移（像素或实际距离单位）
    double yplacement;      // X轴位移（像素或实际距离单位）
    char unit[16];          // 单位，如 "mm", "cm", "m", "pixel"
} VideoDistance;


struct VideoProcessContext
{
    const AVCodec* codec = NULL;
    AVCodecContext* codec_ctx = NULL;   
    SwsContext* sws_ctx = NULL;
    SwsContext* mat_sws_ctx = NULL;

    DecoderParamsConfig decoder_config;
    DetectParamsConfig detect_config;

    // 工作线程
    pthread_t worker_threads[8]; // 最多8个处理线程
    int worker_count;

    PipelineBuffer *input_buffer;
    PipelineBuffer *output_buffer;

    // 统计
    long long processed_frames;
    long long failed_frames;
    pthread_mutex_t stats_mutex;
    int is_opened;

    VideoDistance distance[100];
    volatile int count;
};
typedef struct VideoProcessContext VideoProcessContext;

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

#endif