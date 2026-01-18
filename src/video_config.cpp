#include "video_config.h"
#include <libavutil/pixfmt.h>

VideoCaptureConfig video_capture_config_default(void) {
    VideoCaptureConfig config = {0};

    strcpy(config.device_name, "/dev/video0");
    strcpy(config.input_format, "v4l2");

    config.width = 1280;
    config.height = 720;
    config.frame_rate = 30;
    config.pixel_format = AV_PIX_FMT_YUYV422;
    return config;
}

VideoCaptureConfig video_net_capture_config_default(void) {
    VideoCaptureConfig config = {0};

    strcpy(config.device_name, "/dev/video0");
    strcpy(config.input_format, "v4l2");

    config.width = 1920;
    config.height = 1080;
    config.frame_rate = 30;
    config.pixel_format = AV_PIX_FMT_YUYV422;

    strcpy(config.pDevIP, "192.168.1.18");
    config.iDevPort = 90;
    strcpy(config.pszName, "admin");
    strcpy(config.pszPassword, "");

    // config.sRealPlayInfo.iChannel = 0;
    // config.sRealPlayInfo.iAVType = DATA_VIDEO;
    // config.sRealPlayInfo.iEncodeType = VIDEO_MJPEG;

    return config;
}

VideoCaptureConfig video_net_uni_capture_config_default(void) {
    VideoCaptureConfig config = {0};

    strcpy(config.device_name, "/dev/video0");
    strcpy(config.input_format, "v4l2");

    config.width = 1920;
    config.height = 1080;
    config.frame_rate = 30;
    config.pixel_format = AV_PIX_FMT_YUYV422;

    strcpy(config.ip, "192.168.1.68");
    config.port = 80;
    strcpy(config.username, "admin");
    strcpy(config.password, "admin123");

    // config.sRealPlayInfo.iChannel = 0;
    // config.sRealPlayInfo.iAVType = DATA_VIDEO;
    // config.sRealPlayInfo.iEncodeType = VIDEO_MJPEG;

    return config;
}


VideoEncoderConfig video_encoder_config_default(void) {
    VideoEncoderConfig config = {0};

    strcpy(config.codec_name, "libx264");
    config.width = 1920;
    config.height = 1080;
    config.bit_rate = 2000000;
    config.frame_rate = 5;
    config.gop_size = 10;
    config.max_b_frames = 0;
    strcpy(config.preset, "slow");
    strcpy(config.tune, "zerolatency");
    config.pixel_format = AV_PIX_FMT_YUV420P;

    return config;
}

StreamPublisherConfig publisher_config_default(void) {
    StreamPublisherConfig config = {0};

    strcpy(config.output_url, "rtmp://localhost:1935/live/camera");
    // strcpy(config.output_url, "rtmp://122.51.125.235:1935/live/stream123");
    strcpy(config.format, "flv");

    config.timeout = 30000;
    config.buffer_size = 1024*1024;

    return config;
}

VideoResult video_validate_capture_config(const VideoCaptureConfig* config) {
    if (!config) {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return VIDEO_SUCCESS;
}

VideoResult video_validate_encoder_config(const VideoEncoderConfig* config) {
    if (!config) {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return VIDEO_SUCCESS;
}

VideoResult video_validate_publisher_config(const StreamPublisherConfig* config) {
    if (!config) {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return VIDEO_SUCCESS;
}
