#ifndef PIPELINE_COMMON_H
#define PIPELINE_COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include "video_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>

// 图像格式定义
typedef enum {
    IMAGE_FORMAT_YUV420P = 0,
    IMAGE_FORMAT_RGB24,
    IMAGE_FORMAT_BGR24
} ImageFormat;

// 图像帧结构
typedef struct {
    int width;
    int height;
    ImageFormat format;
    unsigned char* data;
    size_t size;
    uint64_t timestamp;
    int frame_number;
    AVFrame* avframe;
    AVPacket **packets;
    int packet_count;
} ImageFrame;

// 流水线缓冲区
typedef struct {
    ImageFrame* frames;
    int capacity;
    int head;
    int tail;
    int count;
    int abort_request;          // 关闭时置 1，用于唤醒阻塞的 push/pop
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
} PipelineBuffer;

// 函数声明
PipelineBuffer* create_buffer(int capacity);
void destroy_buffer(PipelineBuffer* buffer);

// 阻塞式接口：保留兼容旧代码；实时路径建议使用 try 版本。
int buffer_push(PipelineBuffer* buffer, ImageFrame frame);
int buffer_pop(PipelineBuffer* buffer, ImageFrame* frame);

// 非阻塞式接口：队列满/空时立即返回 -1，不等待。
int buffer_try_push(PipelineBuffer* buffer, ImageFrame frame);
int buffer_try_pop(PipelineBuffer* buffer, ImageFrame* frame);

// 关闭/唤醒接口。
void buffer_abort(PipelineBuffer* buffer);
void buffer_clear_abort(PipelineBuffer* buffer);

// 工具函数。
int buffer_is_empty(PipelineBuffer* buffer);
int buffer_is_full(PipelineBuffer* buffer);
int buffer_get_count(PipelineBuffer* buffer);
void image_frame_release(ImageFrame* frame);

#ifdef __cplusplus
}
#endif

#endif
