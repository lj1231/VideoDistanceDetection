#ifndef VIDEO_MQTT_H
#define VIDEO_MQTT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>
#include "mqttclient.h"

#include "video_net_capture.h"
#include "video_net_process.h"

// 位移数据结构
typedef struct {
    double x;           // X轴位移(mm)
    double y;           // Y轴位移(mm)
    double z;           // Z轴位移(mm)
    double angle;       // 角度偏移(度)
    double velocity;    // 速度(mm/s)
    double acceleration;// 加速度(mm/s²)
    long timestamp;     // 时间戳(毫秒)
    int camera_id;      // 相机ID
    int frame_id;       // 帧ID
    int quality;        // 检测质量(0-100)
} DisplacementData;

// 相机参数结构
typedef struct {
    int camera_id;      // 相机ID
    int resolution;     // 分辨率 0:480p, 1:720p, 2:1080p
    int fps;           // 帧率(1-60)
    double exposure;    // 曝光时间(ms)
    double gain;       // 增益
    int roi_x;         // ROI区域X起点
    int roi_y;         // ROI区域Y起点
    int roi_width;     // ROI宽度
    int roi_height;    // ROI高度
    double threshold;  // 检测阈值
    int mode;          // 工作模式 0:连续, 1:触发
    int save_interval; // 保存间隔(帧)
} CameraParams;

struct VideoMQTTContext
{
    char Username[256];
    char Password[512];
    char Clientid[256];

    mqtt_client_t *client;
    pthread_t publish_thread; // 发布线程
    pthread_t receive_thread; // 接收线程

    VideoNetCaptureContext *unicamera_ctx_;
    VideoProcessContext *process_ctx_;

    int is_opened;
};
typedef struct VideoMQTTContext VideoMQTTContext;

VideoMQTTContext* video_mqtt_create(void);
int video_mqtt_init(VideoMQTTContext* ctx);
int video_mqtt_open(VideoMQTTContext* ctx);
void video_mqtt_close(VideoMQTTContext* ctx);
void video_mqtt_destory(VideoMQTTContext* ctx);

// int video_mqtt_set_camera_ctx(VideoMQTTContext* ctx, VideoV4l2CaptureContext * camera_ctx);
int video_mqtt_set_unicamera_ctx(VideoMQTTContext* ctx, VideoNetCaptureContext * unicamera_ctx_);
int video_mqtt_set_process_ctx(VideoMQTTContext* ctx, VideoProcessContext * process_ctx);


#endif
