#include <signal.h>
#include <unistd.h>
#include "format_converter.h"
#include "stream_publisher.h"
// #include "video_capture.h"
#include "video_common.h"
// #include "video_encoder.h"

#include "pipeline_common.h"
#include "video_net_capture.h"
#include "video_net_encoder.h"
#include "video_net_process.h"

int main() {

    // av_log_set_level(AV_LOG_DEBUG);

    PipelineBuffer* buf_capture_to_process = create_buffer(10);
    PipelineBuffer* buf_process_to_encode = create_buffer(10);
    PipelineBuffer* buf_encode_to_stream = create_buffer(10);

    if (!buf_capture_to_process || !buf_process_to_encode || !buf_encode_to_stream) {
        fprintf(stderr, "Failed to create buffers\n");
        return -1;
    }

    VideoNetCaptureContext* capture = video_net_capture_create();
    VideoProcessContext* process = video_process_create(1);
    VideoNetEncoderContext* encoder = video_net_encoder_create(1);


    VideoCaptureConfig capture_config = video_net_capture_config_default();
    VideoEncoderConfig encoder_config = video_encoder_config_default();

    video_net_capture_init(capture, &capture_config);
    video_net_encoder_init(encoder,&encoder_config);

    // capture
    capture_set_output_buffer(capture, buf_capture_to_process);
    video_process_set_buffers(process, buf_capture_to_process, buf_process_to_encode);
    video_net_encoder_set_buffers(encoder,buf_process_to_encode,buf_encode_to_stream);


    video_net_capture_open(capture);
    video_process_open(process);
    video_net_encoder_open(encoder);

    while(1)
    {
        sleep(1);
    }

    video_net_encoder_destory(encoder);
    video_process_destroy(process);
    video_net_capture_destory(capture);

    return 0;
}