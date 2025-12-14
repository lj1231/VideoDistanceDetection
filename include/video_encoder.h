#ifndef VIDEO_ENCODER_H
#define VIDEO_ENCODER_H

#include "video_common.h"
#include "video_config.h"
// #include "video_log.h"


typedef struct VideoEncoderContext VideoEncoderContext;

//
VideoEncoderContext *video_encoder_create(void);
int video_encoder_init(VideoEncoderContext *ctx, const VideoEncoderConfig *config);
void video_encoder_destory(VideoEncoderContext *ctx);

//
int video_encoder_open(VideoEncoderContext *ctx);
int video_encoder_close(VideoEncoderContext *ctx);
int video_encoder_is_opened(VideoEncoderContext *ctx);

//
VideoResult video_encoder_send_frame(VideoEncoderContext *ctx, AVFrame *frame);
VideoResult video_encoder_receive_packet(VideoEncoderContext *ctx, AVPacket **packet);
VideoResult video_encoder_encode_frame(VideoEncoderContext *ctx, AVFrame *frame, AVPacket ***packets, int *packet_count);

// 刷新编码器（获取剩余数据包）
VideoResult video_encoder_flush(VideoEncoderContext *ctx, AVPacket ***packets, int *packet_count);

// 信息获取
int video_encoder_get_width(const VideoEncoderContext *ctx);
int video_encoder_get_height(const VideoEncoderContext *ctx);
AVRational video_encoder_get_timebase(const VideoEncoderContext *ctx);

// 资源管理
void video_encoder_free_packets(AVPacket **packets, int packet_count);

#endif
