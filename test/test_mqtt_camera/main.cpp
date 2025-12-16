
#include <signal.h>
#include <unistd.h>

#include "format_converter.h"
#include "video_common.h"
#include "pipeline_common.h"
#include "video_v4l2_capture.h"
#include "video_net_encoder.h"
#include "video_net_process.h"
#include "stream_net_publisher.h"
#include "video_mqtt.h"

static int g_running = 1;

// signal handler
void signal_handler(int sig)
{
    g_running = 0;
    printf("\nReceived signal %d, shutting down...\n", sig);
}

int main()
{
    av_log_set_level(AV_LOG_DEBUG);

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    VideoResult ret;

    PipelineBuffer *buf_capture_to_process = create_buffer(10);
    PipelineBuffer *buf_process_to_encode = create_buffer(10);
    PipelineBuffer *buf_encode_to_stream = create_buffer(10);

    if (!buf_capture_to_process || !buf_process_to_encode)
    {
        fprintf(stderr, "Failed to create buffers\n");
        return -1;
    }

    VideoV4l2CaptureContext *capture = video_v4l2_capture_create();
    VideoProcessContext *process = video_process_create(1);
    VideoNetEncoderContext *encoder = video_net_encoder_create(1);
    VideoMQTTContext* mqtt = video_mqtt_create();


    VideoCaptureConfig capture_config = video_net_capture_config_default();
    VideoEncoderConfig encoder_config = video_encoder_config_default();


    video_v4l2_capture_init(capture, &capture_config);
    video_net_encoder_init(encoder, &encoder_config);
    video_mqtt_init(mqtt);


    // capture
    capture_set_output_buffer(capture, buf_capture_to_process);
    video_process_set_buffers(process, buf_capture_to_process, buf_process_to_encode);
    video_net_encoder_set_buffers(encoder, buf_process_to_encode, buf_encode_to_stream);

    video_v4l2_capture_open(capture);
    video_process_open(process);
    video_net_encoder_open(encoder);
    video_mqtt_open(mqtt);

    video_mqtt_set_camera_ctx(mqtt, capture);
    video_mqtt_set_process_ctx(mqtt, process);

    while (g_running)
    {
        sleep(1);
    }

    video_mqtt_destory(mqtt);
    video_net_encoder_destory(encoder);
    video_process_destroy(process);
    video_v4l2_capture_destory(capture);

    return 0;
}
