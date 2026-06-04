#ifndef VIDEO_CONFIG_H
#define VIDEO_CONFIG_H

#include "video_common.h"
#include <stdint.h>

// camera params
typedef struct
{
    char ip[128];
    unsigned int port;
    char username[256];
    char password[256];

} CameraParamsConfig;


// video params
typedef struct
{
    uint8_t stream;                       /*!< 码流类型：0-主码流，1-子码流，2-子码流2 */
    uint8_t streamType;                   /*!< 码流类型：0-视频流，1-复合流 */
    uint8_t videoEncType;                 /*!< 视频编码类型：0-h264，1-MPEG4，2-MJPEG，3-h265 */
    uint8_t videoEncH264Complexity;       /*!< 视频编码复杂度(h264可用)：0-低，1-中，2-高 */
    uint8_t enableSvc;                    /*!< SVC功能(h264可用)：0-不启用，1-启用，2-自动 */
    uint8_t videoEncH265Complexity;       /*!< 视频编码复杂度(h264可用)：0-低，1-中，2-高 */
    int width;
    int height;
    uint8_t videoFrameRate;               /*!< 视频帧率：1,2,4,6,8,10,12,15,16,18,20,22,25 */
    uint16_t intervalFrameI;              /*!< I帧间隔，[1,400] */
    uint16_t videoBitrate;                /*!< 视频码率：32,64,128,256,512,1024,2048,4096,6144,8192,16384 */
    uint8_t bitrateType;                  /*!< 码率类型：0-定码率，1-变码率 */
    uint8_t picQuality;                   /*!< 图像质量(变码率可用)：[1,5] */
    uint8_t streamSmooth;                 /*!< 码流平滑，[1,100] 清晰<->平滑 */

} VideoParamsConfig;


// decoder params
typedef struct
{
    char decoder_name[128];
    int width;
    int height;
} DecoderParamsConfig;


// encoder params
typedef struct
{
    char encoder_name[256];
    char url[256];
    int width;
    int height;
    int bit_rate;
    int frame_rate;
} EncoderParamsConfig;


// detect params
typedef struct
{
    /* 相机内参 */
    double fx;   /*!< 焦距 x */
    double fy;   /*!< 焦距 y */
    double cx;   /*!< 主点 x */
    double cy;   /*!< 主点 y */

    /* 畸变参数 */
    double k1;   /*!< 径向畸变系数1 */
    double k2;   /*!< 径向畸变系数2 */
    double p1;   /*!< 切向畸变系数1 */
    double p2;   /*!< 切向畸变系数2 */
    double k3;   /*!< 径向畸变系数3 */

    double min_axis_length;
    double max_axis_length;
    double min_axis_ratio;
    double fit_error_thresh;
    double min_contour_points;
    double marker_radius;
    int check_coding_dot;
    double canny_low_thresh;
    double canny_high_thresh;

} DetectParamsConfig;

// load config
CameraParamsConfig camera_params_config_load(const char *file_path);

VideoParamsConfig video_params_config_load(const char *file_path);

DecoderParamsConfig decoder_params_config_load(const char *file_path);

EncoderParamsConfig encoder_params_config_load(const char *file_path);

DetectParamsConfig detect_params_config_load(const char *file_path);


#endif