#ifndef VIDEO_CONFIG_H
#define VIDEO_CONFIG_H

#include "video_common.h"

// #include <IPCNetSDK.h>
// #include <NET_CGI.h>
// #include <SearchDevice.h>
// #include "curl.h"
// #include "libxml/parser.h"
// #include "libxml/xmlmemory.h"

// 视频采集配置
typedef struct
{
    char device_name[256];
    char input_format[64];
    int width;
    int height;
    int frame_rate;
    int pixel_format;

    char pDevIP[128];
    unsigned int iDevPort;
    char pszName[256];
    char pszPassword[256];

    char ip[128];
    unsigned int port;
    char username[256];
    char password[256];

    // S_REALPLAY_INFO sRealPlayInfo;

} VideoCaptureConfig;

// 视频编码配置
typedef struct
{
    char codec_name[256];
    int width;
    int height;
    int bit_rate;  // 码率
    int frame_rate;
    int gop_size;      // GOP大小
    int max_b_frames;  // B帧数量
    char preset[32];   // 预设
    char tune[32];     // 调优
    int pixel_format;  // 像素格式
} VideoEncoderConfig;

// 视频发布配置
typedef struct
{
    char output_url[512];
    char format[64];
    int timeout;
    int buffer_size;
} StreamPublisherConfig;

//
VideoCaptureConfig video_net_capture_config_default(void);
VideoCaptureConfig video_net_uni_capture_config_default(void);
VideoCaptureConfig video_capture_config_default(void);
VideoEncoderConfig video_encoder_config_default(void);
StreamPublisherConfig publisher_config_default(void);

//
VideoResult video_validate_capture_config(const VideoCaptureConfig* config);
VideoResult video_validate_encoder_config(const VideoEncoderConfig* config);
VideoResult video_validate_publisher_config(const StreamPublisherConfig* config);

#endif