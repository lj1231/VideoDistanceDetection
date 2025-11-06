#ifndef VIDEO_CONFIG_H
#define VIDEO_CONFIG_H

#include "video_common.h"

// 
typedef struct
{
    char device_name[256];
    char input_format[64];
    int width;
    int height;
    int frame_rate;
    int pixel_format;

} VideoCaptureConfig;

//
typedef struct
{
    char codec_name[256];
    int width;
    int height;
    int bit_rate;       // 码率
    int frame_rate;
    int gop_size;       // GOP大小
    int max_b_frames;   // B帧数量
    char preset[32];    // 预设
    char tune[32];      // 调优
    int pixel_format;   // 像素格式

} VideoEncoderConfig;

//
typedef struct
{
    char output_url[512];
    char format[64];
    int timeout;
    int buffer_size;
} StreamPublisherConfig;

//
VideoCaptureConfig video_capture_config_default(void);
VideoEncoderConfig video_encoder_config_default(void);
StreamPublisherConfig publisher_config_default(void);

//
VideoResult video_validate_capture_config(const VideoCaptureConfig *config);
VideoResult video_validate_encoder_config(const VideoEncoderConfig *config);
VideoResult video_validate_publisher_config(const StreamPublisherConfig *config);

#endif