
#include <signal.h>
#include <unistd.h>
#include "format_converter.h"
// #include "stream_publisher.h"
// #include "video_capture.h"
#include "video_common.h"
// #include "video_encoder.h"

#include "pipeline_common.h"
#include "video_v4l2_capture.h"
#include "video_net_encoder.h"
#include "video_net_process.h"
#include "stream_net_publisher.h"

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
    // StreamNetPublisherContext *publisher = stream_net_publisher_create();


    VideoCaptureConfig capture_config = video_net_capture_config_default();
    VideoEncoderConfig encoder_config = video_encoder_config_default();
    // StreamPublisherConfig publisher_config = publisher_config_default();


    video_v4l2_capture_init(capture, &capture_config);
    video_net_encoder_init(encoder, &encoder_config);
    // stream_net_publisher_init(publisher, &publisher_config);

    // capture
    capture_set_output_buffer(capture, buf_capture_to_process);
    video_process_set_buffers(process, buf_capture_to_process, buf_process_to_encode);
    video_net_encoder_set_buffers(encoder, buf_process_to_encode, buf_encode_to_stream);
    // stream_set_input_buffer(publisher,buf_encode_to_stream);

    video_v4l2_capture_open(capture);
    video_process_open(process);
    video_net_encoder_open(encoder);

    // stream_net_publisher_open(publisher);

    while (g_running)
    {
        sleep(1);
    }

    // stream_net_publisher_destroy(publisher);
    video_net_encoder_destory(encoder);
    video_process_destroy(process);
    video_v4l2_capture_destory(capture);

    return 0;
}