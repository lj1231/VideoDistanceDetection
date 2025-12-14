// video_process.h
#ifndef VIDEO_NET_PROCESS_H
#define VIDEO_NET_PROCESS_H

#include "pipeline_common.h"
#include "video_common.h"

typedef struct VideoProcessContext VideoProcessContext;

// 函数声明
VideoProcessContext* video_process_create(int worker_count);
VideoResult video_process_destroy(VideoProcessContext* ctx);
VideoResult video_process_open(VideoProcessContext* ctx);
VideoResult video_process_close(VideoProcessContext* ctx);
VideoResult video_process_set_buffers(VideoProcessContext* ctx, PipelineBuffer* input, PipelineBuffer* output);
void video_process_set_parameters(VideoProcessContext* ctx, int denoise, int sharpen, int contrast, float contrast_factor);

// 内部函数
void* process_worker_thread(void* arg);
// void process_image_frame(VideoProcessContext* ctx, ImageFrame* frame);

#endif