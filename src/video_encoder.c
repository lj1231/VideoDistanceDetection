// video_encoder.c
#include "video_encoder.h"

struct VideoEncoderContext
{
    AVCodecContext *codec_ctx;
    VideoEncoderConfig config;
    int is_opened;
};

//
VideoEncoderContext *video_encoder_create(void)
{
    VideoEncoderContext *ctx = (VideoEncoderContext *)calloc(1, sizeof(VideoEncoderContext));
    if (!ctx)
    {
        return NULL;
    }

    ctx->is_opened = 0;
    return ctx;
}

int video_encoder_init(VideoEncoderContext *ctx, const VideoEncoderConfig *config)
{
    if (!ctx || !config)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    VideoResult ret = video_validate_encoder_config(config);
    if (ret != VIDEO_SUCCESS)
    {
        return ret;
    }

    memcpy(&ctx->config, config, sizeof(VideoEncoderConfig));
    return VIDEO_SUCCESS;
}

void video_encoder_destory(VideoEncoderContext *ctx)
{
    if (ctx)
    {
        video_encoder_close(ctx);
        free(ctx);
    }
}

//
int video_encoder_open(VideoEncoderContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

    AVCodec *codec = avcodec_find_encoder_by_name(ctx->config.codec_name);
    if (!codec)
    {
        codec = avcodec_find_encoder(AV_CODEC_ID_H264);
        if (!codec)
        {
            video_log(LOG_LEVEL_ERROR, "Cannot find H.264 encoder");
            return VIDEO_ERROR_CODEC_NOT_FOUND;
        }
    }

    ctx->codec_ctx = avcodec_alloc_context3(codec);
    if (!ctx->codec_ctx)
    {
        video_log(LOG_LEVEL_ERROR, "Cannot allocate encoder context");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->codec_ctx->width = ctx->config.width;
    ctx->codec_ctx->height = ctx->config.height;
    ctx->codec_ctx->pix_fmt = ctx->config.pixel_format;
    // ctx->codec_ctx->time_base = (AVRational){1, ctx->config.frame_rate};
    ctx->codec_ctx->time_base = (AVRational){1, 90000};
    ctx->codec_ctx->framerate = (AVRational){ctx->config.frame_rate, 1};
    ctx->codec_ctx->bit_rate = ctx->config.bit_rate;
    ctx->codec_ctx->gop_size = ctx->config.gop_size;
    ctx->codec_ctx->max_b_frames = ctx->config.max_b_frames;

    // 强制编码器使用输入帧的时间戳
    // ctx->codec_ctx->flags |= AV_CODEC_FLAG_COPY_OPAQUE;


    if (codec->id == AV_CODEC_ID_H264)
    {
        av_opt_set(ctx->codec_ctx->priv_data, "preset", ctx->config.preset, 0);
        av_opt_set(ctx->codec_ctx->priv_data, "tune", ctx->config.tune, 0);
    }

    int ret = avcodec_open2(ctx->codec_ctx, codec, NULL);
    if (ret < 0)
    {
        video_log(LOG_LEVEL_ERROR, "Cannot open encoder");
        avcodec_free_context(&ctx->codec_ctx);
        return VIDEO_ERROR_OPEN_FAILED;
    }

    ctx->is_opened = 1;
    video_log(LOG_LEVEL_INFO, "Video encoder opened: %s, %dx%d",
              ctx->config.codec_name, ctx->config.width, ctx->config.height);

    return VIDEO_SUCCESS;
}

int video_encoder_close(VideoEncoderContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->codec_ctx)
    {
        // avcodec_close(ctx->codec_ctx);
        avcodec_free_context(&ctx->codec_ctx);
        ctx->codec_ctx = NULL;
    }

    ctx->is_opened = 0;
    return VIDEO_SUCCESS;
}

int video_encoder_is_opened(VideoEncoderContext *ctx)
{
    return ctx && ctx->is_opened;
}

//
VideoResult video_encoder_send_frame(VideoEncoderContext *ctx, AVFrame *frame)
{
}
VideoResult video_encoder_receive_packet(VideoEncoderContext *ctx, AVPacket **packet)
{
}

VideoResult video_encoder_encode_frame(VideoEncoderContext *ctx, AVFrame *frame, AVPacket ***packets, int *packet_count)
{
    if (!ctx || !packets || !packet_count)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (!ctx->is_opened)
    {
        return VIDEO_ERROR_OPEN_FAILED;
    }

    *packets = NULL;
    *packet_count = 0;

    if (!ctx->codec_ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 将frame发送到编码器上下文
    int ret = avcodec_send_frame(ctx->codec_ctx, frame);
    if (ret < 0)
    {
        return VIDEO_ERROR_ENCODE_FAILED;
    }

    AVPacket **packet_list = NULL;
    int count = 0;
    int capacity = 10;

    packet_list = (AVPacket **)calloc(capacity, sizeof(AVPacket *));
    if (!packet_list)
    {
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    while (ret >= 0)
    {
        AVPacket *packet = av_packet_alloc();
        if (!packet)
        {
            video_encoder_free_packets(packet_list, count);
            return VIDEO_ERROR_ALLOC_FAILED;
        }

        ret = avcodec_receive_packet(ctx->codec_ctx, packet);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
        {
            av_packet_free(&packet);
            break;
        }
        else if (ret < 0)
        {
            av_packet_free(&packet);
            video_encoder_free_packets(packet_list, count);
            return VIDEO_ERROR_ENCODE_FAILED;
        }

        // 动态扩容
        if (count >= capacity)
        {
            capacity *= 2;
            AVPacket **new_list = (AVPacket **)realloc(packet_list, capacity * sizeof(AVPacket *));
            if (!new_list)
            {
                av_packet_free(&packet);
                video_encoder_free_packets(packet_list, count);
                return VIDEO_ERROR_ALLOC_FAILED;
            }
            packet_list = new_list;
        }

        packet_list[count++] = packet;
    }

    *packets = packet_list;
    *packet_count = count;

    return VIDEO_SUCCESS;
}

// 信息获取
int video_encoder_get_width(const VideoEncoderContext *ctx)
{
    return ctx && ctx->codec_ctx ? ctx->codec_ctx->width : 0;
}

int video_encoder_get_height(const VideoEncoderContext *ctx)
{
    return ctx && ctx->codec_ctx ? ctx->codec_ctx->height : 0;
}

AVRational video_encoder_get_timebase(const VideoEncoderContext *ctx)
{
    AVRational default_timebase = {1, 1000};
    return ctx && ctx->codec_ctx ? ctx->codec_ctx->time_base : default_timebase;
}

// 资源管理
void video_encoder_free_packets(AVPacket **packets, int packet_count)
{
    if (!packets)
    {
        return;
    }

    for (int i = 00; i < packet_count; i++)
    {
        if (packets[i])
        {
            av_packet_free(&packets[i]);
        }
    }

    free(packets);
}