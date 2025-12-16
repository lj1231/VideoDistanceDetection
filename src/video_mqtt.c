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

    // 提取 brightness 字段
    cJSON *imaging_params = cJSON_GetObjectItem(root, "imaging_params");
    if (imaging_params != NULL)
    {
        cJSON *brightness = cJSON_GetObjectItem(imaging_params, "brightness");
        if (brightness != NULL)
        {
            printf("brightness (数字): %f\n", brightness->valuedouble);

            // 相机驱动函数调用
            if (g_mqtt_ctx == NULL || g_mqtt_ctx->camera_ctx_ == NULL || g_mqtt_ctx->camera_ctx_->camera == NULL)
            {
                return;
            }

            // 设置曝光时间
            if (v4l2_set_exposure(g_mqtt_ctx->camera_ctx_->camera, brightness->valuedouble) == -1)
            {
                fprintf(stderr, "曝光时间设置失败\n");
                v4l2_cleanup(g_mqtt_ctx->camera_ctx_->camera);
                return;
            }
        }
    }
    else
    {
        printf("未找到 imaging_params 字段\n");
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

int video_mqtt_set_process_ctx(VideoMQTTContext *ctx, VideoProcessContext *process_ctx)
{
    ctx->process_ctx_ = process_ctx;
}
