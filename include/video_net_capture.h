#ifndef VIDEO_NET_CAPTURE_H
#define VIDEO_NET_CAPTURE_H

#include "video_common.h"
#include "video_config.h"
#include "video_log.h"
#include "pipeline_common.h"
#include "sdk.h"

struct VideoNetCaptureContext
{
    CameraParamsConfig camera_config;
    VideoParamsConfig video_config;
    PipelineBuffer *output_buffer;

    UNIV_DEV_LOGIN_PARAM dev;
    uint64_t userID = 0;
    uint64_t playHandle;

    uint64_t frame_number;
    int is_opened;
};

typedef struct VideoNetCaptureContext VideoNetCaptureContext;

//
VideoNetCaptureContext *video_net_capture_create(void);
int video_net_capture_init(VideoNetCaptureContext *ctx);
VideoResult video_net_capture_open(VideoNetCaptureContext *ctx);
VideoResult video_net_capture_close(VideoNetCaptureContext *ctx);
VideoResult video_net_capture_destory(VideoNetCaptureContext *ctx);

int video_net_capture_is_open(VideoNetCaptureContext *ctx);

// 设置输出缓冲区
void capture_set_output_buffer(VideoNetCaptureContext* ctx, PipelineBuffer* buffer);


#endif