#ifndef VIDEO_ENCODER_H
#define VIDEO_ENCODER_H

#include "video_config.h"
#include "pipeline_common.h"



struct VideoNetEncoderContext
{
    int64_t frame_index;
    pthread_t worker_threads[8];
    int worker_count;

    PipelineBuffer *input_buffer;
    PipelineBuffer *output_buffer;

    const AVCodec *codec = NULL;
    AVCodecContext *codec_ctx = NULL;
    AVStream *out_stream = NULL;
    AVFormatContext *ofmt_ctx = NULL;

    EncoderParamsConfig encoder_config;

    long long processed_frames;
    long long failed_frames;
    pthread_mutex_t stats_mutex;
    int is_opened;
    int is_codec_opened;
};
typedef struct VideoNetEncoderContext VideoNetEncoderContext;

//
VideoNetEncoderContext *video_net_encoder_create(int worker_count);
int video_net_encoder_init(VideoNetEncoderContext *ctx);
VideoResult video_net_encoder_destory(VideoNetEncoderContext *ctx);

// 
VideoResult video_net_encoder_open(VideoNetEncoderContext *ctx);
VideoResult video_net_encoder_open_new(VideoNetEncoderContext* ctx);
int video_net_encoder_close(VideoNetEncoderContext *ctx);
int video_net_encoder_is_opened(VideoNetEncoderContext *ctx);

//
VideoResult video_net_encoder_send_frame(VideoNetEncoderContext *ctx, AVFrame *frame);
VideoResult video_net_encoder_receive_packet(VideoNetEncoderContext *ctx, AVPacket **packet);
VideoResult video_net_encoder_encode_frame(VideoNetEncoderContext *ctx, AVFrame *frame, AVPacket ***packets, int *packet_count);

// 信息获取
int video_net_encoder_get_width(const VideoNetEncoderContext *ctx);
int video_net_encoder_get_height(const VideoNetEncoderContext *ctx);
AVRational video_net_encoder_get_timebase(const VideoNetEncoderContext *ctx);

// 资源管理
void video_net_encoder_free_packets(AVPacket **packets, int packet_count);

VideoResult video_net_encoder_set_buffers(VideoNetEncoderContext* ctx, PipelineBuffer* input, PipelineBuffer* output);

#endif
