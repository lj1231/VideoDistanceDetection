#ifndef VIDEO_COMMON_H
#define VIDEO_COMMON_H

#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavdevice/avdevice.h>
#include <libswscale/swscale.h>

#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    VIDEO_SUCCESS = 0,
    VIDEO_ERROR_INVALID_PARAM = -1,
    VIDEO_ERROR_ALLOC_FAILED = -2,
    VIDEO_ERROR_OPEN_FAILED = -3,
    VIDEO_ERROR_CODEC_NOT_FOUND = -4,
    VIDEO_ERROR_STREAM_NOT_FOUND = -5,
    VIDEO_ERROR_IO_FAILED = -6,
    VIDEO_ERROR_ENCODE_FAILED = -7,
    VIDEO_ERROR_DECODE_FAILED = -8,
    VIDEO_ERROR_TIMEOUT = -9
} VideoResult;

// 日志级别
typedef enum {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN = 1,
    LOG_LEVEL_INFO = 2,
    LOG_LEVEL_DEBUG = 3
} LogLevel;

// 通用回调函数类型
typedef void (*ErrorCallback)(const char* message, int error_code, void* user_data);
typedef void (*StatusCallback)(const char* status, void* user_data);

// 全局初始化
VideoResult video_global_init(void);

// 日志函数
void video_set_log_level(LogLevel level);
void video_log(LogLevel level, const char* format, ...);

// 
int avframe_to_png(AVFrame *frame, const char *output_path);
int avframe_to_jpg(AVFrame *frame, const char *output_path);


#endif