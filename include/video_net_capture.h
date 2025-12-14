#ifndef VIDEO_NET_CAPTURE_H
#define VIDEO_NET_CAPTURE_H

#include "video_common.h"
#include "video_config.h"
#include "video_log.h"
#include "pipeline_common.h"

#include <IPCNetSDK.h>
#include <NET_CGI.h>
// #include <SearchDevice.h>
#include "curl.h"
#include "libxml/parser.h"
#include "libxml/xmlmemory.h"

typedef struct VideoNetCaptureContext VideoNetCaptureContext;

//
VideoNetCaptureContext *video_net_capture_create(void);
int video_net_capture_init(VideoNetCaptureContext *ctx, const VideoCaptureConfig *config);
VideoResult video_net_capture_destory(VideoNetCaptureContext *ctx);

//
VideoResult video_net_capture_open(VideoNetCaptureContext *ctx);
VideoResult video_net_capture_close(VideoNetCaptureContext *ctx);
int video_net_capture_is_open(VideoNetCaptureContext *ctx);

//
int video_capture_read_frame(VideoNetCaptureContext *ctx, AVFrame **frame);
int video_capture_seek(VideoNetCaptureContext *ctx, int64_t timestamp);

// 设置输出缓冲区
void capture_set_output_buffer(VideoNetCaptureContext* ctx, PipelineBuffer* buffer);


#endif