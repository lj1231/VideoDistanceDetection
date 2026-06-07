// video_mqtt.c
#include "video_net_process.h"
#include "video_mqtt.h"
#include <cjson/cJSON.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define PORT "1883"
#define SERVERIP "124.222.152.82"
#define DISTANCE_TOPIC "/distance"
#define CAMERA_TOPIC "/camera_params"
#define ROI_TOPIC "/roi"

void *mqtt_publish_thread(void *arg);
void *mqtt_receive_thread(void *arg);
static void interceptor_handler(void *client, message_data_t *msg);
static VideoMQTTContext *g_mqtt_ctx = NULL;

static double clamp01(double v)
{
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

static int json_get_int(cJSON *obj, const char *name, int default_value)
{
    cJSON *item = cJSON_GetObjectItem(obj, name);
    if (!item || !cJSON_IsNumber(item)) return default_value;
    return item->valueint;
}

static double json_get_double(cJSON *obj, const char *name, double default_value)
{
    cJSON *item = cJSON_GetObjectItem(obj, name);
    if (!item || !cJSON_IsNumber(item)) return default_value;
    return item->valuedouble;
}

static int json_get_enabled(cJSON *obj, const char *name, int default_value)
{
    cJSON *item = cJSON_GetObjectItem(obj, name);
    if (!item) return default_value;
    if (cJSON_IsFalse(item)) return 0;
    if (cJSON_IsTrue(item)) return 1;
    if (cJSON_IsNumber(item)) return item->valueint != 0;
    return default_value;
}

static void clear_rois(VideoProcessContext *process_ctx)
{
    if (!process_ctx) return;
    pthread_mutex_lock(&process_ctx->roi_mutex);
    process_ctx->roi_count = 0;
    memset(process_ctx->rois, 0, sizeof(process_ctx->rois));
    pthread_mutex_unlock(&process_ctx->roi_mutex);
}

static void handle_roi_config(cJSON *root)
{
    if (!g_mqtt_ctx || !g_mqtt_ctx->process_ctx_)
    {
        printf("[MQTT][ROI] process_ctx_ 尚未初始化，忽略本次 ROI 配置。\n");
        return;
    }

    VideoProcessContext *process_ctx = g_mqtt_ctx->process_ctx_;
    MeasureROI tmp_rois[MAX_MEASURE_ROIS];
    memset(tmp_rois, 0, sizeof(tmp_rois));
    int tmp_count = 0;

    cJSON *roi_type = cJSON_GetObjectItem(root, "roi_type");
    const char *type_str = (roi_type && cJSON_IsString(roi_type)) ? roi_type->valuestring : "";

    // 新前端多测点格式：{ roi_type:"measure_points", count:n, points:[...] }
    cJSON *points = cJSON_GetObjectItem(root, "points");
    if (points && cJSON_IsArray(points))
    {
        int n = cJSON_GetArraySize(points);
        for (int i = 0; i < n && tmp_count < MAX_MEASURE_ROIS; ++i)
        {
            cJSON *p = cJSON_GetArrayItem(points, i);
            if (!p || !cJSON_IsObject(p)) continue;

            MeasureROI roi;
            memset(&roi, 0, sizeof(roi));
            roi.id = json_get_int(p, "id", tmp_count + 1);
            roi.enabled = json_get_enabled(p, "enabled", 1);
            roi.norm_x = clamp01(json_get_double(p, "norm_x", 0.0));
            roi.norm_y = clamp01(json_get_double(p, "norm_y", 0.0));
            roi.norm_w = clamp01(json_get_double(p, "norm_w", 0.0));
            roi.norm_h = clamp01(json_get_double(p, "norm_h", 0.0));

            if (roi.enabled && roi.norm_w > 0.0001 && roi.norm_h > 0.0001)
            {
                tmp_rois[tmp_count++] = roi;
            }
        }
    }
    // // 兼容旧单 ROI 格式：{ roi_type:"target_fitting", norm_x, norm_y, norm_w, norm_h }
    // else if (cJSON_GetObjectItem(root, "norm_x") && cJSON_GetObjectItem(root, "norm_y"))
    // {
    //     MeasureROI roi;
    //     memset(&roi, 0, sizeof(roi));
    //     roi.id = 1;
    //     roi.enabled = 1;
    //     roi.norm_x = clamp01(json_get_double(root, "norm_x", 0.0));
    //     roi.norm_y = clamp01(json_get_double(root, "norm_y", 0.0));
    //     roi.norm_w = clamp01(json_get_double(root, "norm_w", 1.0));
    //     roi.norm_h = clamp01(json_get_double(root, "norm_h", 1.0));
    //     if (roi.norm_w > 0.0001 && roi.norm_h > 0.0001)
    //     {
    //         tmp_rois[tmp_count++] = roi;
    //     }
    // }
    else
    {
        printf("[MQTT][ROI] 未识别的 ROI JSON，roi_type=%s\n", type_str);
        return;
    }

    pthread_mutex_lock(&process_ctx->roi_mutex);
    process_ctx->roi_count = tmp_count;
    memset(process_ctx->rois, 0, sizeof(process_ctx->rois));
    for (int i = 0; i < tmp_count; ++i)
    {
        process_ctx->rois[i] = tmp_rois[i];
    }
    pthread_mutex_unlock(&process_ctx->roi_mutex);

    printf("[MQTT][ROI] 已更新测点 ROI 配置，count=%d\n", tmp_count);
    for (int i = 0; i < tmp_count; ++i)
    {
        printf("[MQTT][ROI] P%d: x=%.4f y=%.4f w=%.4f h=%.4f enabled=%d\n",
               tmp_rois[i].id,
               tmp_rois[i].norm_x,
               tmp_rois[i].norm_y,
               tmp_rois[i].norm_w,
               tmp_rois[i].norm_h,
               tmp_rois[i].enabled);
    }
}

void *mqtt_publish_thread(void *arg)
{
    VideoMQTTContext *ctx = (VideoMQTTContext *)arg;

    char buf[4096] = {0};
    mqtt_message_t msg;
    memset(&msg, 0, sizeof(msg));

    msg.qos = (mqtt_qos_t)1;
    msg.payload = (void *)buf;

    while (ctx->is_opened)
    {
        if (ctx->process_ctx_ != NULL)
        {
            int count = ctx->process_ctx_->count;
            if (count > MAX_DISTANCE_RESULTS) count = MAX_DISTANCE_RESULTS;

            static int mqtt_log_count = 0;
            if (++mqtt_log_count % 50 == 0)
            {
                printf("mqtt ctx->process_ctx_->count:%d\n", count);
            }

            if (count > 0)
            {
                VideoDistance first = ctx->process_ctx_->distance[0];
                int offset = 0;
                offset += snprintf(buf + offset, sizeof(buf) - offset,
                                   "{\"type\":\"measure_points_data\","
                                   "\"id\":\"%ld\","
                                   "\"ts\":%ld,"
                                   "\"xplacement\":%lf,"
                                   "\"yplacement\":%lf,"
                                   "\"zplacement\":%lf,"
                                   "\"count\":%d,"
                                   "\"points\":[",
                                   (long)first.id,
                                   (long)first.timestamp,
                                   first.xplacement,
                                   first.yplacement,
                                   first.zplacement,
                                   count);

                for (int i = 0; i < count && offset < (int)sizeof(buf) - 256; ++i)
                {
                    VideoDistance d = ctx->process_ctx_->distance[i];
                    offset += snprintf(buf + offset, sizeof(buf) - offset,
                                       "%s{\"id\":%ld,\"valid\":%s,\"ts\":%ld,\"xplacement\":%lf,\"yplacement\":%lf,\"zplacement\":%lf}",
                                       (i == 0 ? "" : ","),
                                       (long)d.id,
                                       d.valid ? "true" : "false",
                                       (long)d.timestamp,
                                       d.xplacement,
                                       d.yplacement,
                                       d.zplacement);
                }

                snprintf(buf + offset, sizeof(buf) - offset, "]}");

                mqtt_publish(ctx->client, DISTANCE_TOPIC, &msg);

                printf("[MQTT][DATA] count=%d first_id=%ld x=%lf y=%lf z=%lf\n",
                       count, (long)first.id, first.xplacement, first.yplacement, first.zplacement);
            }
        }

        usleep(500000);
    }

    return NULL;
}

void *mqtt_receive_thread(void *arg)
{
    VideoMQTTContext *ctx = (VideoMQTTContext *)arg;
    (void)ctx;
    return NULL;
}

static int32_t set_cfg_contrast_camera(uint64_t userID, uint8_t contrast) {
    UNIV_DEV_CAMERA_PARAM cfg = {0};
    cfg.scene = -1; // 获取当前生效的场景
    int32_t ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
    printf("UNIV_DEV_GetConfig retCode[%d]\n", ret);
    printf("camera scene[%d]\n", cfg.scene);

    cfg.fullParam.basic.videoEffect.contrast=contrast;

    ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
    printf("UNIV_DEV_SetConfig retCode[%d]\n", ret);
    return ret;
}

static int32_t set_cfg_brightness_camera(uint64_t userID, uint8_t brightness) {
    UNIV_DEV_CAMERA_PARAM cfg = {0};
    cfg.scene = -1; // 获取当前生效的场景
    int32_t ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
    printf("UNIV_DEV_GetConfig retCode[%d]\n", ret);
    printf("camera scene[%d]\n", cfg.scene);

    cfg.fullParam.basic.videoEffect.brightness=brightness;

    ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
    printf("UNIV_DEV_SetConfig retCode[%d]\n", ret);
    return ret;
}

// set focus params
static int32_t set_cfg_camera_focus(uint64_t userID, UNIV_DEV_CAMERA_FOCUS *cfg_focus, uint32_t zoom_ration) {
    UNIV_DEV_CAMERA_PARAM get_cfg = {0};
    get_cfg.scene = -1; // 获取当前生效的场景
    int32_t ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_CAMERA, &get_cfg, sizeof(get_cfg));
    printf("UNIV_DEV_GetConfig retCode[%d]\n", ret);
    printf("camera mode[%d]\n", get_cfg.fullParam.extra.focus.mode);
    printf("camera initialize[%d]\n", get_cfg.fullParam.extra.focus.initialize);
    printf("camera sensitivity[%d]\n", get_cfg.fullParam.extra.focus.sensitivity);
    printf("camera minFocusLength[%d]\n", get_cfg.fullParam.extra.focus.minFocusLength);
    printf("camera ratioLimit[%d]\n", get_cfg.fullParam.extra.focus.ratioLimit);
    printf("camera ratioShow[%d]\n", get_cfg.fullParam.extra.focus.ratioShow);
    printf("camera alg[%d]\n", get_cfg.fullParam.extra.focus.alg);

    // UNIV_DEV_CAMERA_PARAM set_cfg = {0};
    // set_cfg.fullParam.extra.focus.mode = cfg_focus->mode;
    // set_cfg.fullParam.extra.focus.initialize = cfg_focus->initialize;
    // set_cfg.fullParam.extra.focus.sensitivity = cfg_focus->sensitivity;
    // set_cfg.fullParam.extra.focus.minFocusLength = cfg_focus->minFocusLength;
    // set_cfg.fullParam.extra.focus.ratioLimit = cfg_focus->ratioLimit;
    // set_cfg.fullParam.extra.focus.ratioShow = cfg_focus->ratioShow;
    // set_cfg.fullParam.extra.focus.alg = cfg_focus->alg;
    // ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_CAMERA, &set_cfg, sizeof(set_cfg));
    // printf("UNIV_DEV_SetConfig retCode[%d]\n", ret);


    uint32_t zoom_ration_cfg = {0};
    zoom_ration_cfg = zoom_ration;
    ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_PTZ_ZOOM_RATION, &zoom_ration_cfg, sizeof(zoom_ration_cfg));
    printf("UNIV_DEV_SetConfig retCode[%d]\n", ret);
    printf("camera zoom_ration_cfg[%d]\n", zoom_ration_cfg);

    ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_PTZ_ZOOM_RATION, &zoom_ration_cfg, sizeof(zoom_ration_cfg));
    printf("UNIV_DEV_GetConfig retCode[%d]\n", ret);
    printf("camera zoom_ration_cfg[%d]\n", zoom_ration_cfg);

    return ret;
}

// 数据回调函数
static void interceptor_handler(void *client, message_data_t *msg)
{
    (void)client;

    int payload_len = msg->message->payloadlen;
    char *json_data = (char *)malloc(payload_len + 1);
    if (!json_data) return;

    memcpy(json_data, msg->message->payload, payload_len);
    json_data[payload_len] = '\0';

    MQTT_LOG_I("-----------------------------------------------------------------------------------");
    MQTT_LOG_I("%s:%d %s()...\ntopic: %s\nmessage:%s", __FILE__, __LINE__, __FUNCTION__, msg->topic_name, json_data);
    MQTT_LOG_I("-----------------------------------------------------------------------------------");

    cJSON *root = cJSON_Parse(json_data);
    if (root == NULL)
    {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL)
        {
            fprintf(stderr, "[MQTT] 解析 JSON 错误: %s\n", error_ptr);
        }
        free(json_data);
        return;
    }

    if (strcmp(msg->topic_name, ROI_TOPIC) == 0)
    {
        handle_roi_config(root);
        cJSON_Delete(root);
        free(json_data);
        return;
    }

    // 相机参数配置需要相机已经初始化。
    if (g_mqtt_ctx == NULL || g_mqtt_ctx->unicamera_ctx_ == NULL || g_mqtt_ctx->unicamera_ctx_->userID == 0)
    {
        printf("[MQTT] 相机未初始化，无法设置参数。\n");
        cJSON_Delete(root);
        free(json_data);
        return;
    }

    uint64_t userID = g_mqtt_ctx->unicamera_ctx_->userID;

    // ==========================================
    // 模块 A: 解析并下发相机核心参数 (camera_param)
    // ==========================================
    cJSON *camera_param = cJSON_GetObjectItem(root, "camera_param");
    if (camera_param != NULL)
    {
        cJSON *fullParam = cJSON_GetObjectItem(camera_param, "fullParam");
        if (fullParam != NULL)
        {
            // 【核心模式：Read-Modify-Write】
            UNIV_DEV_CAMERA_PARAM cfg = {0};
            cfg.scene = -1; 
            int32_t ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
            
            if (ret == 0) // 获取成功才进行修改
            {
                // --- 提取基础参数 (Basic) ---
                cJSON *basic = cJSON_GetObjectItem(fullParam, "basic");
                if (basic)
                {
                    // 图像调节 (videoEffect)
                    cJSON *videoEffect = cJSON_GetObjectItem(basic, "videoEffect");
                    if (videoEffect) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(videoEffect, "brightness"))) cfg.fullParam.basic.videoEffect.brightness = item->valueint;
                        if ((item = cJSON_GetObjectItem(videoEffect, "contrast")))   cfg.fullParam.basic.videoEffect.contrast = item->valueint;
                        if ((item = cJSON_GetObjectItem(videoEffect, "saturation"))) cfg.fullParam.basic.videoEffect.saturation = item->valueint;
                        if ((item = cJSON_GetObjectItem(videoEffect, "sharpness")))  cfg.fullParam.basic.videoEffect.sharpness = item->valueint;
                        if ((item = cJSON_GetObjectItem(videoEffect, "hue")))        cfg.fullParam.basic.videoEffect.hue = item->valueint;
                    }
                    
                    // 曝光参数 (exposure)
                    cJSON *exposure = cJSON_GetObjectItem(basic, "exposure");
                    if (exposure) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(exposure, "mode")))    cfg.fullParam.basic.exposure.mode = item->valueint;
                        if ((item = cJSON_GetObjectItem(exposure, "shutter"))) cfg.fullParam.basic.exposure.shutter = item->valueint;
                        if ((item = cJSON_GetObjectItem(exposure, "gain")))    cfg.fullParam.basic.exposure.gain = item->valueint;
                    }
                    
                    // 白平衡 (whiteBalance)
                    cJSON *whiteBalance = cJSON_GetObjectItem(basic, "whiteBalance");
                    if (whiteBalance) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(whiteBalance, "mode")))  cfg.fullParam.basic.whiteBalance.mode = item->valueint;
                        if ((item = cJSON_GetObjectItem(whiteBalance, "rGain"))) cfg.fullParam.basic.whiteBalance.rGain = item->valueint;
                        if ((item = cJSON_GetObjectItem(whiteBalance, "bGain"))) cfg.fullParam.basic.whiteBalance.bGain = item->valueint;
                    }
                }

                // --- 提取额外参数 (Extra) ---
                cJSON *extra = cJSON_GetObjectItem(fullParam, "extra");
                if (extra)
                {
                    // 聚焦 (focus)
                    cJSON *focus = cJSON_GetObjectItem(extra, "focus");
                    if (focus) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(focus, "mode")))        cfg.fullParam.extra.focus.mode = item->valueint;
                        if ((item = cJSON_GetObjectItem(focus, "sensitivity"))) cfg.fullParam.extra.focus.sensitivity = item->valueint;
                    }

                    // 镜像 (mirror)
                    cJSON *mirror = cJSON_GetObjectItem(extra, "mirror");
                    if (mirror) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(mirror, "mode"))) cfg.fullParam.extra.mirror.mode = item->valueint;
                    }

                    // 旋转 (rotate)
                    cJSON *rotate = cJSON_GetObjectItem(extra, "rotate");
                    if (rotate) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(rotate, "mode"))) cfg.fullParam.extra.rotate.mode = item->valueint;
                    }

                    // 日夜切换 (dayNightSwitch)
                    cJSON *dayNightSwitch = cJSON_GetObjectItem(extra, "dayNightSwitch");
                    if (dayNightSwitch) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(dayNightSwitch, "mode"))) cfg.fullParam.extra.dayNightSwitch.mode = item->valueint;
                    }

                    // 阴影校正 (shadingCorrection)
                    cJSON *shadingCorrection = cJSON_GetObjectItem(extra, "shadingCorrection");
                    if (shadingCorrection) {
                        cJSON *item;
                        if ((item = cJSON_GetObjectItem(shadingCorrection, "mode"))) cfg.fullParam.extra.shadingCorrection.mode = item->valueint;
                    }
                }

                // 将整合好的配置一次性下发给相机
                ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
                printf("[MQTT] 已下发全量参数配置, UNIV_DEV_SetConfig (CAMERA) retCode[%d]\n", ret);
            }
            else
            {
                printf("[MQTT] 获取相机当前参数失败 (retCode=%d)，放弃本次参数覆盖。\n", ret);
            }
        }
    }

    // ==========================================
    // 模块 B: 解析并下发云台倍率 (zoom_ratio)
    // ==========================================
    cJSON *zoom_ratio = cJSON_GetObjectItem(root, "zoom_ratio");
    if (zoom_ratio != NULL)
    {
        uint32_t zoom_val = (uint32_t)zoom_ratio->valueint;
        int32_t ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_PTZ_ZOOM_RATION, &zoom_val, sizeof(zoom_val));
        printf("[MQTT] 已下发 Zoom 倍率[%d], UNIV_DEV_SetConfig (ZOOM) retCode[%d]\n", zoom_val, ret);
    }



    cJSON_Delete(root);
    free(json_data);
}

VideoMQTTContext *video_mqtt_create(void)
{
    VideoMQTTContext *ctx = (VideoMQTTContext *)malloc(sizeof(VideoMQTTContext));
    if (!ctx)
    {
        return NULL;
    }
    memset(ctx, 0, sizeof(VideoMQTTContext));

    return ctx;
}

int video_mqtt_init(VideoMQTTContext *ctx)
{
    mqtt_log_init();

    ctx->client = mqtt_lease();

    strcpy(ctx->Username, "SQ");
    strcpy(ctx->Password, "hustb226");
    strcpy(ctx->Clientid, "mqttx_281dc505");

    // 设置MQTT三元组
    mqtt_set_port(ctx->client, PORT);
    mqtt_set_host(ctx->client, SERVERIP);
    mqtt_set_client_id(ctx->client, ctx->Clientid);
    mqtt_set_user_name(ctx->client, ctx->Username);
    mqtt_set_password(ctx->client, ctx->Password);
    mqtt_set_clean_session(ctx->client, 1);

    ctx->is_opened = 0;

    return 0;
}

int video_mqtt_open(VideoMQTTContext *ctx)
{
    int ret;

    // 参数校验
    if (!ctx || !ctx->client)
    {
        return -1;
    }

    // mqtt 连接
    ret = mqtt_connect(ctx->client);
    if (ret != 0)
    {
        printf("mqtt connect no\n");
        return -1;
    }
    printf("mqtt connect ok\n");

    // 消息订阅
    mqtt_subscribe(ctx->client, CAMERA_TOPIC, QOS0, interceptor_handler);
    mqtt_subscribe(ctx->client, ROI_TOPIC, QOS0, interceptor_handler);
    g_mqtt_ctx = ctx;

    ctx->is_opened = 1;

    // 创建发布线程
    ret = pthread_create(&ctx->publish_thread, NULL, mqtt_publish_thread, ctx);
    if (ret != 0)
    {
        MQTT_LOG_E("create mqtt publish thread fail");
        mqtt_disconnect(ctx->client);
        return -1;
    }
    printf("mqtt open ok\n");

    return 0;
}

void video_mqtt_close(VideoMQTTContext *ctx)
{
    ctx->is_opened = 0;
    mqtt_disconnect(ctx->client);
}

void video_mqtt_destory(VideoMQTTContext *ctx)
{
    video_mqtt_close(ctx);
}

int video_mqtt_set_unicamera_ctx(VideoMQTTContext *ctx, VideoNetCaptureContext *unicamera_ctx_)
{
    if(unicamera_ctx_==NULL)
    {
        return -1;
    }
    ctx->unicamera_ctx_ = unicamera_ctx_;
    return 0; // 🚀 修复无返回值警告
}

int video_mqtt_set_process_ctx(VideoMQTTContext *ctx, VideoProcessContext *process_ctx)
{
    if(process_ctx==NULL)
    {
        return -1;
    }
    ctx->process_ctx_ = process_ctx;
    return 0; // 🚀 修复无返回值警告
}