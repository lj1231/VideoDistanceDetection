// main.c
#include "stream_publisher.h"
#include "video_capture.h"
#include "video_encoder.h"
#include "video_common.h"
#include "format_converter.h"
#include <unistd.h>
#include <signal.h>

static int g_running = 1;

// signal handler
void signal_handler(int sig)
{
    g_running = 0;
    printf("\nReceived signal %d, shutting down...\n", sig);
}

void status_callback(const char *status, void *user_data)
{
    printf("[STATUS] %s\n", status);
}

void error_callback(const char *message, int error_code, void *user_data)
{
    printf("[ERROR] %s (code: %d)\n", message, error_code);
}

int main(int argc, char **argv)
{
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    int ret;
    ret = video_global_init();
    if (ret != VIDEO_SUCCESS)
    {
        printf("Global initialization failed: %d\n", ret);
        return 1;
    }

    video_set_log_level(LOG_LEVEL_INFO);

    // create module
    VideoCaptureContext *capture = video_capture_create();
    VideoEncoderContext *encoder = video_encoder_create();
    StreamPublisherContext *publisher = stream_publisher_create();
    FormatConverter *converter = NULL;
    if (!capture || !encoder)
    {
        printf("Failed to create context\n");
        goto cleanup;
    }

    // config module
    VideoCaptureConfig capture_config = video_capture_config_default();
    VideoEncoderConfig encoder_config = video_encoder_config_default();
    StreamPublisherConfig publisher_config = publisher_config_default();

    // init module
    ret = video_capture_init(capture, &capture_config);
    if (ret != VIDEO_SUCCESS)
    {
        goto cleanup;
    }
    ret = video_encoder_init(encoder, &encoder_config);
    if (ret != VIDEO_SUCCESS)
    {
        goto cleanup;
    }
    ret = stream_publisher_init(publisher, &publisher_config);
    if (ret != VIDEO_SUCCESS)
    {
        goto cleanup;
    }

    // open device
    ret = video_capture_open(capture);
    if (ret != VIDEO_SUCCESS)
        goto cleanup;
    ret = video_encoder_open(encoder);
    if (ret != VIDEO_SUCCESS)
        goto cleanup;
    ret = stream_publisher_set_video_params(publisher,
                                            video_encoder_get_width(encoder),    // 宽度
                                            video_encoder_get_height(encoder),   // 高度
                                            AV_CODEC_ID_H264,                    // 编码器ID
                                            AV_PIX_FMT_YUV420P,                  // 像素格式
                                            video_encoder_get_timebase(encoder), // 时间基
                                            400000);
    if (ret != VIDEO_SUCCESS)
        goto cleanup;
    ret = stream_publisher_connect(publisher);
    if (ret != VIDEO_SUCCESS)
        goto cleanup;
    ret = stream_publisher_write_header(publisher);
    if (ret != VIDEO_SUCCESS)
        goto cleanup;

    // 创建格式转换器 (YUYV422 -> YUV420P)
    converter = format_converter_create(1280, 720, AV_PIX_FMT_YUYV422, 1280, 720, AV_PIX_FMT_YUV420P);

    // start stream
    static int frame_count = 0;
    AVRational timebase = {1, 90000}; // 90kHz时间基
    int fps = 30;                     // 您的帧率

    while (g_running)
    {
        AVFrame *frame = NULL;
        AVFrame *converted_frame = NULL;

        ret = video_capture_read_frame(capture, &frame);
        if (ret == VIDEO_SUCCESS && frame)
        {
            printf("CAPTURE - PTS: %lld, DTS: %lld\n", frame->pts, frame->pkt_dts);
            ret = format_converter_convert(converter, frame, &converted_frame);
            if (ret != VIDEO_SUCCESS)
            {
                video_log(LOG_LEVEL_ERROR, "Format conversion failed: %d", ret);
                av_frame_free(&frame);
                usleep(10000);
                continue;
            }

            converted_frame->pts = frame_count * timebase.den / fps;
            converted_frame->pkt_dts = converted_frame->pts;
            printf("CONVERTED - PTS: %lld, DTS: %lld\n", converted_frame->pts, converted_frame->pkt_dts);

            AVPacket **packets = NULL;
            int packet_count = 0;

            ret = video_encoder_encode_frame(encoder, converted_frame, &packets, &packet_count);
            if (ret == VIDEO_SUCCESS && packet_count > 0)
            {
                for (int i = 0; i < packet_count; i++)
                {
                    printf("ENCODED PACKET %d - PTS: %lld, DTS: %lld\n",
                           i, packets[i]->pts, packets[i]->dts);
                }

                ret = stream_publisher_write_packets(publisher, packets, packet_count);
                // ret = stream_publisher_write_packet(publisher, packets[0]);
                video_encoder_free_packets(packets, packet_count);
            }
            av_frame_free(&frame);

            frame_count++;
            if (frame_count % 10 == 0)
            {
                // printf("Frames processed: %d\n", frame_count);
                // char path[256];
                // sprintf(path, "../image/%d.%s", frame_count, "jpg");
                // avframe_to_png(frame, path);
            }
        }
    }

cleanup:
    if (publisher)
    {
        stream_publisher_write_trailer(publisher);
        stream_publisher_destroy(publisher);
    }
    if (encoder)
    {
        video_encoder_destory(encoder);
    }
    if (capture)
    {
        video_capture_destory(capture);
    }

    return 0;
}