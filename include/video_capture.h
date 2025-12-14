#ifndef VIDEO_CAPTURE_H
#define VIDEO_CAPTURE_H

#include "video_common.h"
#include "video_config.h"
// #include "video_log.h"



typedef struct VideoCaptureContext VideoCaptureContext;

//
VideoCaptureContext *video_capture_create(void);
int video_capture_init(VideoCaptureContext *ctx, const VideoCaptureConfig *config);
void video_capture_destory(VideoCaptureContext *ctx);

//
int video_capture_open(VideoCaptureContext *ctx);
int video_capture_close(VideoCaptureContext *ctx);
int video_capture_is_open(VideoCaptureContext *ctx);

VideoResult video_net_capture_open(VideoCaptureContext *ctx);
VideoResult video_net_capture_close(VideoCaptureContext *ctx);

//
int video_capture_read_frame(VideoCaptureContext *ctx, AVFrame **frame);
int video_capture_seek(VideoCaptureContext *ctx, int64_t timestamp);


#endif