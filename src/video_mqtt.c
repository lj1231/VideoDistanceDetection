// video_mqtt.c
#include "video_mqtt.h"
#include <cjson/cJSON.h>

#define PORT "1883"
#define SERVERIP "120.27.205.147"
#define DISTANCE_TOPIC "/distance"
#define CAMERA_TOPIC "/camera_params"

struct VideoMQTTContext
{
    char Username[256];
    char Password[512];
    char Clientid[256];

    mqtt_client_t *client;
    pthread_t publish_thread; // 发布线程
    pthread_t receive_thread; // 接收线程

    VideoV4l2CaptureContext *camera_ctx_;
    VideoNetCaptureContext *unicamera_ctx_;
    VideoProcessContext *process_ctx_;

    int is_opened;
};

void *mqtt_publish_thread(void *arg);
void *mqtt_receive_thread(void *arg);
static void interceptor_handler(void *client, message_data_t *msg);
static VideoMQTTContext *g_mqtt_ctx = NULL;

void *mqtt_publish_thread(void *arg)
{
    VideoMQTTContext *ctx = (VideoMQTTContext *)arg;

    char buf[256] = {0};
    mqtt_message_t msg;
    memset(&msg, 0, sizeof(msg));

    msg.qos = (mqtt_qos_t)1;
    msg.payload = (void *)buf;
    while (ctx->is_opened)
    // while (1)
    {
        if (ctx->process_ctx_ != NULL)
        {
            printf("ok\n");
            VideoDistance distance_data;
            distance_data.displacement = ctx->process_ctx_->distance.displacement;
            distance_data.timestamp = ctx->process_ctx_->distance.timestamp;
            strncpy(distance_data.unit, "mm", sizeof(distance_data.unit) - 1);

            sprintf(buf,
                    "{\"id\":\"123\",\"version\":\"1.0\","
                    "\"timestamp\":%lld,"
                    "\"params\":{"
                    "\"displacement\":{"
                    "\"value\":%.2f,"
                    "\"unit\":\"%s\""
                    "}"
                    "}}",
                    distance_data.timestamp,
                    distance_data.displacement,
                    distance_data.unit);

            mqtt_publish(ctx->client, DISTANCE_TOPIC, &msg);
        }

        sleep(2);
    }

    return NULL;
}

void *mqtt_receive_thread(void *arg)
{
    VideoMQTTContext *ctx = (VideoMQTTContext *)arg;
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
    MQTT_LOG_I("-----------------------------------------------------------------------------------");
    MQTT_LOG_I("%s:%d %s()...\ntopic: %s\nmessage:%s", __FILE__, __LINE__, __FUNCTION__, msg->topic_name, (char *)msg->message->payload);
    MQTT_LOG_I("-----------------------------------------------------------------------------------");

    // 根据指令修改相机参数
    char *json_data = (char *)msg->message->payload;

    cJSON *root = cJSON_Parse(json_data);
    if (root == NULL)
    {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL)
        {
            fprintf(stderr, "解析JSON错误: %s\n", error_ptr);
        }
        return;
    }

    // 提取 imaging_params 字段
    cJSON *imaging_params = cJSON_GetObjectItem(root, "imaging_params");
    if (imaging_params != NULL)
    {
        cJSON *brightness = cJSON_GetObjectItem(imaging_params, "brightness");
        if (brightness != NULL)
        {
            printf("brightness (数字): %f\n", brightness->valuedouble);

            // 相机驱动函数调用
            if (g_mqtt_ctx == NULL || g_mqtt_ctx->unicamera_ctx_ == NULL || g_mqtt_ctx->unicamera_ctx_->userID == 0)
            {
                return;
            }
            set_cfg_brightness_camera(g_mqtt_ctx->unicamera_ctx_->userID, (int)brightness->valuedouble);
        }
    }

    // 提取 focus_params 字段
    cJSON *focus_params = cJSON_GetObjectItem(root, "focus_params");
    if(focus_params != NULL){
        cJSON *mode = cJSON_GetObjectItem(focus_params, "mode");
        cJSON *initialize = cJSON_GetObjectItem(focus_params, "initialize");
        cJSON *sensitivity = cJSON_GetObjectItem(focus_params, "sensitivity");
        cJSON *minFocusLength = cJSON_GetObjectItem(focus_params, "minFocusLength");
        cJSON *ratioLimit = cJSON_GetObjectItem(focus_params, "ratioLimit");
        cJSON *ratioShow = cJSON_GetObjectItem(focus_params, "ratioShow");
        cJSON *alg = cJSON_GetObjectItem(focus_params, "alg");
        cJSON *zoom_ration = cJSON_GetObjectItem(focus_params, "zoom_ration");

        UNIV_DEV_CAMERA_FOCUS cfg_focus = {0};
        cfg_focus.mode = mode->valueint;
        cfg_focus.initialize = initialize->valueint;
        cfg_focus.sensitivity = sensitivity->valueint;
        cfg_focus.minFocusLength = minFocusLength->valueint;
        cfg_focus.ratioLimit = ratioLimit->valueint;
        cfg_focus.ratioShow = ratioShow->valueint;
        cfg_focus.alg = alg->valueint;
        set_cfg_camera_focus(g_mqtt_ctx->unicamera_ctx_->userID, &cfg_focus, zoom_ration->valueint);
    }

    cJSON_Delete(root);
}

VideoMQTTContext *video_mqtt_create(void)
{
    VideoMQTTContext *ctx = (VideoMQTTContext *)malloc(sizeof(VideoMQTTContext));
    if (!ctx)
    {
        return NULL;
    }

    memset(ctx, 0, sizeof(VideoMQTTContext));

    ctx->camera_ctx_ = NULL;

    return ctx;
}

int video_mqtt_init(VideoMQTTContext *ctx)
{
    mqtt_log_init();

    ctx->client = mqtt_lease();

    //  Username "MQTT3"
    //  Password "123456"
    //  Clientid "mqttx_3bd29b3d"
    strcpy(ctx->Username, "MQTT3");
    strcpy(ctx->Password, "123456");
    strcpy(ctx->Clientid, "mqttx_3bd29b3d");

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
        return -1;
    }

    // // 创建接收线程
    // ret = pthread_create(&ctx->receive_thread, NULL, mqtt_receive_thread, ctx);
    // if (ret != 0) {
    //     MQTT_LOG_E("create mqtt publish thread fail");
    //     mqtt_disconnect(ctx->client);
    //     return -1;
    // }

    // 消息订阅
    mqtt_subscribe(ctx->client, CAMERA_TOPIC, QOS0, interceptor_handler);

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

int video_mqtt_set_camera_ctx(VideoMQTTContext *ctx, VideoV4l2CaptureContext *camera_ctx)
{
    ctx->camera_ctx_ = camera_ctx;
}


int video_mqtt_set_unicamera_ctx(VideoMQTTContext *ctx, VideoNetCaptureContext *unicamera_ctx_)
{
    ctx->unicamera_ctx_ = unicamera_ctx_;
}

int video_mqtt_set_process_ctx(VideoMQTTContext *ctx, VideoProcessContext *process_ctx)
{
    ctx->process_ctx_ = process_ctx;
}
