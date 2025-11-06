#ifndef VIDEO_MONITOR_H
#define VIDEO_MONITOR_H

#include <curl/curl.h>
#include <pthread.h>
#include "video_common.h"
#include "video_config.h"

// 监控服务器相机参数变化

// 相机参数结构
// typedef struct {
//     int width;
//     int height;
//     int fps;
//     int bitrate;
//     int brightness;
//     int contrast;
//     int saturation;
//     int sharpness;
//     int exposure;
//     int white_balance;
// } videoParams;

// 监控回调函数类型
typedef void (*ParameterChangeCallback)(VideoCaptureConfig* new_params);

// 监控配置
typedef struct {
    char server_url[256];
    char device_id[64];
    char api_key[128];
    int poll_interval;  // 轮询间隔(秒)
    int timeout_sec;    // 超时时间
} VideoMonitorConfig;

// // 监控上下文
// typedef struct {
//     pthread_t monitor_thread;
//     int is_running;

//     VideoMonitorConfig config;
//     // videoParams current_params;
//     // videoParams server_params;

//     VideoCaptureConfig current_video_config;
//     VideoCaptureConfig server_video_config;

//     // 回调函数
//     ParameterChangeCallback on_parameter_change;
//     void* callback_user_data;

//     // 线程同步
//     // pthread_mutex_t mutex;

//     // 统计信息
//     int total_queries;
//     int parameter_changes;
//     int failed_queries;

// } VideoMonitor;

typedef struct VideoMonitorContext VideoMonitorContext;

// 函数声明
VideoMonitorContext* video_monitor_create(void);
void video_monitor_destroy(VideoMonitorContext* monitor);

VideoResult video_monitor_init(VideoMonitorContext* monitor, const VideoMonitorConfig* monitor_config, const VideoCaptureConfig* video_config);
VideoResult video_monitor_open(VideoMonitorContext* monitor);
VideoResult video_monitor_close(VideoMonitorContext* monitor);

// 获取与应用参数
VideoCaptureConfig* video_monitor_get_current_params(VideoMonitorContext* monitor);
void video_monitor_set_current_params(VideoMonitorContext* monitor);

VideoMonitorConfig video_monitor_config_default(void);

#endif