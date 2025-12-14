#ifndef video_v4l2_CAPTURE_H
#define video_v4l2_CAPTURE_H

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

typedef struct VideoV4l2CaptureContext VideoV4l2CaptureContext;

//
VideoV4l2CaptureContext *video_v4l2_capture_create(void);
int video_v4l2_capture_init(VideoV4l2CaptureContext *ctx, const VideoCaptureConfig *config);
VideoResult video_v4l2_capture_destory(VideoV4l2CaptureContext *ctx);

//
VideoResult video_v4l2_capture_open(VideoV4l2CaptureContext *ctx);
VideoResult video_v4l2_capture_close(VideoV4l2CaptureContext *ctx);
int video_v4l2_capture_is_open(VideoV4l2CaptureContext *ctx);

//
int video_capture_read_frame(VideoV4l2CaptureContext *ctx, AVFrame **frame);
int video_capture_seek(VideoV4l2CaptureContext *ctx, int64_t timestamp);

// 设置输出缓冲区
void capture_set_output_buffer(VideoV4l2CaptureContext* ctx, PipelineBuffer* buffer);


#endif