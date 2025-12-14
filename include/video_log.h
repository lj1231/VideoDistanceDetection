#ifndef VIDEO_LOG_H
#define VIDEO_LOG_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// #include <libavformat/avformat.h>
// #include <libavcodec/avcodec.h>
// // #include <libavdevice/avdevice.h>
// #include <libswscale/swscale.h>
// #include <libavutil/avutil.h>
// #include <libavutil/imgutils.h>
// #include <libavutil/opt.h>
// #include <libavutil/pixfmt.h>

// 日志级别
typedef enum {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN = 1,
    LOG_LEVEL_INFO = 2,
    LOG_LEVEL_DEBUG = 3
} LogLevel;

// 日志函数
void video_set_log_level(LogLevel level);
void video_log(LogLevel level, const char* format, ...);

// 
// int avframe_to_png(AVFrame *frame, const char *output_path);
// int avframe_to_jpg(AVFrame *frame, const char *output_path);


#endif