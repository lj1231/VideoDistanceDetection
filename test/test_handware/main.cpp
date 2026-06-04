#include <signal.h>
#include <unistd.h>
#include "video_common.h"
#include "pipeline_common.h"
#include "video_net_capture.h"
#include "video_net_encoder.h"
#include "video_net_process.h"
#include "video_mqtt.h"

static volatile int g_running = 1;
// static volatile sig_atomic_t g_running = 1;
static volatile sig_atomic_t g_stopping = 0;

VideoNetCaptureContext *capture = NULL;
VideoProcessContext *process = NULL;
VideoNetEncoderContext *encoder = NULL;
VideoMQTTContext* mqtt = NULL;

// signal handler
// void signal_handler(int sig)
// {
//     g_running = 0;
//     printf("\nReceived signal %d, shutting down...\n", sig);

//     if (capture) {
//         video_net_capture_destory(capture);
//         capture = NULL;
//     }

//     if (process) {
//         video_process_destroy(process);
//         process = NULL;
//     }

//     if (encoder) {
//         video_net_encoder_destory(encoder);
//         encoder=NULL;
//     }

//     if(mqtt)
//     {
//         video_mqtt_destory(mqtt);
//         mqtt = NULL;
//     }

//     exit(0);
// }



void signal_handler(int sig)
{
    if (g_stopping)
    {
        return;
    }

    g_stopping = 1;
    g_running = 0;
}



void cleanup(void)
{
    printf("Cleaning up resources...\n");
    
    if (capture) {
        video_net_capture_destory(capture);
        capture = NULL;
    }
    
    printf("Cleanup done\n");
}

int main()
{
    // av_log_set_level(AV_LOG_DEBUG);
    av_log_set_level(AV_LOG_ERROR);
    // av_log_set_level(AV_LOG_INFO);
    // av_log_set_level(AV_LOG_TRACE);


    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // atexit(cleanup);

    VideoResult ret;
    PipelineBuffer *buf_capture_to_process = create_buffer(2);
    PipelineBuffer *buf_process_to_encode = create_buffer(2);
    PipelineBuffer *buf_encode_to_stream = create_buffer(2);

    if (!buf_capture_to_process || !buf_process_to_encode)
    {
        fprintf(stderr, "Failed to create buffers\n");
        return -1;
    }

    // create
    capture = video_net_capture_create();
    process = video_process_create(1);
    encoder = video_net_encoder_create(1);
    mqtt = video_mqtt_create();

    // init
    video_net_capture_init(capture);
    video_process_init(process);
    video_net_encoder_init(encoder);
    video_mqtt_init(mqtt);

    // buffer
    capture_set_output_buffer(capture, buf_capture_to_process);
    video_process_set_buffers(process, buf_capture_to_process, buf_process_to_encode);
    video_net_encoder_set_buffers(encoder, buf_process_to_encode, buf_encode_to_stream);

    // 先绑定上下文，再打开 MQTT。
    // 否则 MQTT 一旦很早收到 /roi 或 /camera_params 消息，回调里可能拿不到 process/capture。
    mqtt->unicamera_ctx_ = capture;
    mqtt->process_ctx_ = process;

    // open
    video_net_capture_open(capture);
    video_process_open(process);
    video_net_encoder_open(encoder);
    video_mqtt_open(mqtt);

    // video_mqtt_set_unicamera_ctx(mqtt, capture);
    // printf("mqtt capture ok\n");

    // video_mqtt_set_process_ctx(mqtt, process);
    // printf("mqtt process ok\n");

    while (g_running)
    {
        usleep(100000);
    }

    printf("\nStopping modules...\n");

    // 1. 先停 MQTT，避免它继续访问 process/capture。
    if (mqtt)
    {
        video_mqtt_destory(mqtt);
        mqtt = NULL;
        printf("mqtt stopped\n");
    }

    // 2. 先停数据源 capture。实时系统关闭时必须先断源头，避免相机回调继续写队列。
    if (capture)
    {
        video_net_capture_destory(capture);
        capture = NULL;
        printf("capture stopped\n");
    }

    // 3. 再停 process。process_close 会 abort 输入/输出队列，唤醒阻塞线程。
    if (process)
    {
        video_process_destroy(process);
        process = NULL;
        printf("process stopped\n");
    }

    // 4. 最后停 encoder。
    if (encoder)
    {
        video_net_encoder_destory(encoder);
        encoder = NULL;
        printf("encoder stopped\n");
    }

    if (buf_capture_to_process)
    {
        destroy_buffer(buf_capture_to_process);
        buf_capture_to_process = NULL;
    }
    if (buf_process_to_encode)
    {
        destroy_buffer(buf_process_to_encode);
        buf_process_to_encode = NULL;
    }
    if (buf_encode_to_stream)
    {
        destroy_buffer(buf_encode_to_stream);
        buf_encode_to_stream = NULL;
    }

    printf("All modules stopped\n");

    return 0;
}
