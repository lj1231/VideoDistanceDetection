#include "video_capture.h"

struct VideoCaptureContext
{
    AVFormatContext *format_ctx;
    AVCodecContext *codec_ctx;
    AVStream *video_stream;
    int video_stream_index;

    VideoCaptureConfig config;

    int is_opened;
};

//
VideoCaptureContext *video_capture_create(void)
{
    VideoCaptureContext *ctx = (VideoCaptureContext *)calloc(1, sizeof(VideoCaptureContext));

    if (ctx == NULL)
    {
        return NULL;
    }

    ctx->video_stream_index = -1;
    ctx->is_opened = 0;

    return ctx;
}

int video_capture_init(VideoCaptureContext *ctx, const VideoCaptureConfig *config)
{
    if (!ctx || !config)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    VideoResult ret = video_validate_capture_config(config);
    if (ret != VIDEO_SUCCESS)
    {
        return ret;
    }

    memcpy(&ctx->config, config, sizeof(VideoCaptureConfig));
    return VIDEO_SUCCESS;
}

void video_capture_destory(VideoCaptureContext *ctx)
{
    if (ctx)
    {
        video_capture_close(ctx);
        free(ctx);
    }
}

//
int video_capture_open(VideoCaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // already open
    if (ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

    AVDictionary *options = NULL;

    char video_size[32] = {0};
    snprintf(video_size, sizeof(video_size), "%dx%d", ctx->config.width, ctx->config.height);
    av_dict_set(&options, "video_size", video_size, 0);

    char framerate[16] = {0};
    snprintf(framerate, sizeof(framerate), "%d", ctx->config.frame_rate);
    av_dict_set(&options, "framerate", framerate, 0);

    AVInputFormat *input_format = av_find_input_format(ctx->config.input_format);
    if (!input_format)
    {
        av_dict_free(&options);
        return VIDEO_ERROR_CODEC_NOT_FOUND;
    }

    AVFormatContext *format_ctx = NULL;
    int ret = avformat_open_input(&format_ctx, ctx->config.device_name, input_format, &options);
    av_dict_free(&options);

    if (ret < 0)
    {
        return VIDEO_ERROR_OPEN_FAILED;
    }
    ctx->format_ctx = format_ctx;

    //
    ret = avformat_find_stream_info(ctx->format_ctx, NULL);
    if (ret < 0)
    {
        video_capture_close(ctx);
        return VIDEO_ERROR_STREAM_NOT_FOUND;
    }

    for (unsigned int i = 0; i < ctx->format_ctx->nb_streams; i++)
    {
        if (ctx->format_ctx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO)
        {
            ctx->video_stream_index = i;
            ctx->video_stream = ctx->format_ctx->streams[i];
            break;
        }
    }

    if (ctx->video_stream_index == -1)
    {
        video_capture_close(ctx);
        return VIDEO_ERROR_STREAM_NOT_FOUND;
    }

    //
    AVCodecParameters *codec_par = ctx->video_stream->codecpar;
    AVCodec *decoder = avcodec_find_decoder(codec_par->codec_id);
    if (!decoder)
    {
        video_capture_close(ctx);
        return VIDEO_ERROR_CODEC_NOT_FOUND;
    }

    ctx->codec_ctx = avcodec_alloc_context3(decoder);
    if (!ctx->codec_ctx)
    {
        video_log(LOG_LEVEL_ERROR, "Cannot allocate codec context");
        video_capture_close(ctx);
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ret = avcodec_parameters_to_context(ctx->codec_ctx, codec_par);
    if (ret < 0)
    {
        video_log(LOG_LEVEL_ERROR, "Cannot copy codec parameters");
        video_capture_close(ctx);
        return VIDEO_ERROR_CODEC_NOT_FOUND;
    }

    ret = avcodec_open2(ctx->codec_ctx, decoder, NULL);
    if (ret < 0)
    {
        video_log(LOG_LEVEL_ERROR, "Cannot open codec");
        video_capture_close(ctx);
        return VIDEO_ERROR_OPEN_FAILED;
    }

    ctx->is_opened = 1;

    return VIDEO_SUCCESS;
}

int video_capture_close(VideoCaptureContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->codec_ctx)
    {
        avcodec_close(ctx->codec_ctx);
        avcodec_free_context(&ctx->codec_ctx);
        ctx->codec_ctx = NULL;
    }

    if (ctx->format_ctx)
    {
        avformat_close_input(&ctx->format_ctx);
        ctx->format_ctx = NULL;
    }

    ctx->video_stream = NULL;
    ctx->video_stream_index = -1;
    ctx->is_opened = -1;

    return VIDEO_SUCCESS;
}

int video_capture_is_open(VideoCaptureContext *ctx)
{
}

//
int video_capture_read_frame(VideoCaptureContext *ctx, AVFrame **frame)
{
    if (!ctx || !frame)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (!ctx->is_opened)
    {
        return VIDEO_ERROR_OPEN_FAILED;
    }

    AVPacket *packet = av_packet_alloc();
    if (!packet)
    {
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    AVFrame *decoded_frame = av_frame_alloc();
    if (!decoded_frame)
    {
        av_packet_free(&packet);
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    while (av_read_frame(ctx->format_ctx, packet) >= 0)
    {
        if (packet->stream_index == ctx->video_stream_index)
        {
            int ret = avcodec_send_packet(ctx->codec_ctx, packet);
            if (ret < 0)
            {
                av_packet_unref(packet);
                continue;
            }

            ret = avcodec_receive_frame(ctx->codec_ctx, decoded_frame);
            if (ret == 0)
            {
                *frame = decoded_frame;
                av_packet_free(&packet);
                return VIDEO_SUCCESS;
            }
        }
        av_packet_unref(packet);
    }

    av_frame_free(&decoded_frame);
    av_packet_free(&packet);

    return VIDEO_ERROR_IO_FAILED;
}

int video_capture_seek(VideoCaptureContext *ctx, int64_t timestamp)
{
}
