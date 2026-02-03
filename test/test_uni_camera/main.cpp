
#include <signal.h>
#include <unistd.h>

#include "format_converter.h"
#include "video_common.h"
#include "pipeline_common.h"
#include "video_v4l2_capture.h"
#include "video_net_capture.h"
#include "video_net_encoder.h"
#include "video_net_process.h"
#include "stream_net_publisher.h"
#include "video_mqtt.h"

static volatile int g_running = 1;

VideoNetCaptureContext *capture = NULL;
VideoProcessContext *process = NULL;
VideoNetEncoderContext *encoder = NULL;
VideoMQTTContext* mqtt = NULL;

// signal handler
void signal_handler(int sig)
{
    g_running = 0;
    printf("\nReceived signal %d, shutting down...\n", sig);

    if (capture) {
        video_net_capture_destory(capture);
        capture = NULL;
    }

    if (process) {
        video_process_destroy(process);
        process = NULL;
    }

    if (encoder) {
        video_net_encoder_destory(encoder);
        encoder=NULL;
    }

    if(mqtt)
    {
        video_mqtt_destory(mqtt);
        mqtt = NULL;
    }

    exit(0);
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
    // av_log_set_level(AV_LOG_ERROR);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // atexit(cleanup);

    VideoResult ret;

    PipelineBuffer *buf_capture_to_process = create_buffer(10);
    PipelineBuffer *buf_process_to_encode = create_buffer(10);
    PipelineBuffer *buf_encode_to_stream = create_buffer(10);

    if (!buf_capture_to_process || !buf_process_to_encode)
    {
        fprintf(stderr, "Failed to create buffers\n");
        return -1;
    }

    capture = video_net_capture_create();
    process = video_process_create(1);
    encoder = video_net_encoder_create(1);
    mqtt = video_mqtt_create();


    VideoCaptureConfig capture_config = video_net_uni_capture_config_default();
    VideoEncoderConfig encoder_config = video_encoder_config_default();


    video_net_capture_init(capture, &capture_config);
    // video_v4l2_capture_init(capture, &capture_config);
    video_net_encoder_init(encoder, &encoder_config);
    video_mqtt_init(mqtt);


    // capture
    capture_set_output_buffer(capture, buf_capture_to_process);
    video_process_set_buffers(process, buf_capture_to_process, buf_process_to_encode);
    video_net_encoder_set_buffers(encoder, buf_process_to_encode, buf_encode_to_stream);

    video_net_capture_open(capture);
    // video_v4l2_capture_open(capture);
    video_process_open(process);
    video_net_encoder_open(encoder);
    video_mqtt_open(mqtt);

    video_mqtt_set_unicamera_ctx(mqtt, capture);
    video_mqtt_set_process_ctx(mqtt, process);

    while (g_running)
    {
        usleep(100000);
    }

    // sleep(2);


    // if(mqtt)
    // {
    //     video_mqtt_destory(mqtt);
    //     mqtt = NULL;
    //     printf("???mqtt\n");
    // }    

    // if (encoder) {
    //     video_net_encoder_destory(encoder);
    //     encoder=NULL;
    //     printf("???encoder\n");

    // }

    // if (process) {
    //     video_process_destroy(process);
    //     process = NULL;
    //     printf("???process\n");
    // }

    // if (capture) {
    //     video_net_capture_destory(capture);
    //     capture = NULL;
    //     printf("???capture\n");

    // }

    return 0;
}
