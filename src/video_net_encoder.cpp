// video_encoder.c
#include "video_net_encoder.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
// #include <libavdevice/avdevice.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>
#include <libavutil/pixdesc.h>
}

VideoNetEncoderContext *video_net_encoder_create(int worker_count)
{
    VideoNetEncoderContext *ctx = (VideoNetEncoderContext *)calloc(1, sizeof(VideoNetEncoderContext));
    if (!ctx)
    {
        return NULL;
    }

    ctx->worker_count = worker_count;
    ctx->input_buffer = NULL;
    ctx->output_buffer = NULL;
    ctx->is_opened = 0;

    return ctx;
}

int video_net_encoder_init(VideoNetEncoderContext *ctx)
{
    int ret;

    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->encoder_config = encoder_params_config_load("../../../config/encoder_config.txt");

    ret = avformat_alloc_output_context2(&ctx->ofmt_ctx, nullptr, "flv", nullptr);
    if (ret < 0)
    {
        printf("Could not allocate output format context!\n");
        exit(1);
    }

    if (!(ctx->ofmt_ctx->oformat->flags & AVFMT_NOFILE))
    {
        ret = avio_open2(&ctx->ofmt_ctx->pb, "rtmp://localhost:1935/live/stream123", AVIO_FLAG_WRITE, nullptr, nullptr);
        if (ret < 0)
        {
            printf("Could not open output IO context!\n");
            exit(1);
        }
    }

    ctx->codec = avcodec_find_encoder_by_name("h264_rkmpp");
    if (!ctx->codec)
    {
        printf("Cannot find encoder\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->out_stream = avformat_new_stream(ctx->ofmt_ctx, ctx->codec);
    if (!ctx->out_stream)
    {
        printf("Cannot find encoder\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->codec_ctx = avcodec_alloc_context3(ctx->codec);
    if (!ctx->codec_ctx)
    {
        printf("Cannot allocate encoder context\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    return VIDEO_SUCCESS;
}

void write_frame(AVCodecContext *codec_ctx, AVFormatContext *fmt_ctx, AVFrame *frame)
{
    AVPacket pkt = {0};
    av_new_packet(&pkt, 0);

    int ret = avcodec_send_frame(codec_ctx, frame);
    if (ret < 0)
    {
        printf("Error sending frame to codec context!\n");
        exit(1);
    }

    ret = avcodec_receive_packet(codec_ctx, &pkt);
    if (ret < 0)
    {
        printf("Error receiving packet from codec context!\n");
        exit(1);
    }

    av_interleaved_write_frame(fmt_ctx, &pkt);
    av_packet_unref(&pkt);
}

// 处理工作线程
void *encoder_worker_thread(void *arg)
{
    VideoNetEncoderContext *ctx = (VideoNetEncoderContext *)arg;
    int thread_id = *(int *)arg;
    printf("Encoder worker thread %d started\n", thread_id);

    while (ctx->is_opened)
    {
        ImageFrame frame;

        // 从输入缓冲区获取帧
        if (buffer_pop(ctx->input_buffer, &frame) == 0)
        {
            // 编码图像帧
            frame.avframe->pts += av_rescale_q(1, ctx->codec_ctx->time_base, ctx->out_stream->time_base);
            write_frame(ctx->codec_ctx, ctx->ofmt_ctx, frame.avframe);

            if (frame.avframe)
            {
                av_frame_free(&frame.avframe);
            }
        }

        if (frame.data)
        {
            free(frame.data);
        }
    }

    printf("Encoder worker thread %d stopped\n", thread_id);
    return NULL;
}

// 设置视频编码器参数
void set_codec_params(AVFormatContext *&fctx, AVCodecContext *&codec_ctx, double width, double height, int fps, int bitrate)
{
    const AVRational dst_fps = {fps, 1};

    codec_ctx->codec_tag = 0;
    codec_ctx->codec_id = AV_CODEC_ID_H264;
    codec_ctx->codec_type = AVMEDIA_TYPE_VIDEO;
    codec_ctx->width = width;
    codec_ctx->height = height;
    codec_ctx->gop_size = fps * 2;
    codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;
    // codec_ctx->pix_fmt = AV_PIX_FMT_NONE;  // Rockchip MPP 使用 NV12

    codec_ctx->max_b_frames = 0; // MPP 不支持 B 帧
    codec_ctx->keyint_min = fps; // 最小关键帧间隔

    codec_ctx->framerate = dst_fps;
    codec_ctx->time_base = av_inv_q(dst_fps);

    codec_ctx->bit_rate = bitrate;
    codec_ctx->rc_buffer_size = bitrate;
    codec_ctx->rc_max_rate = bitrate * 1.2;
    codec_ctx->rc_min_rate = bitrate * 0.8;

    codec_ctx->qmin = 10;
    codec_ctx->qmax = 51;
    codec_ctx->qcompress = 0.6;

    codec_ctx->profile = FF_PROFILE_H264_BASELINE; // 或 MAIN
    codec_ctx->level = 31;                         // Level 3.1

    if (fctx->oformat->flags & AVFMT_GLOBALHEADER)
    {
        codec_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    // 低延迟设置
    codec_ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
    codec_ctx->flags2 |= AV_CODEC_FLAG2_FAST;
}

void initialize_codec_stream(AVStream *&stream, AVCodecContext *&codec_ctx, const AVCodec *&codec)
{
    int ret = avcodec_parameters_from_context(stream->codecpar, codec_ctx);
    if (ret < 0)
    {
        printf("Could not initialize stream codec parameters!\n");
        exit(1);
    }

    AVDictionary *codec_options = nullptr;
    av_dict_set(&codec_options, "profile", "baseline", 0); // baseline profile
    av_dict_set(&codec_options, "level", "3.1", 0);        // level 3.1
    av_dict_set(&codec_options, "preset", "veryfast", 0);
    av_dict_set(&codec_options, "tune", "zerolatency", 0);

    // 关键帧设置
    av_dict_set(&codec_options, "g", "60", 0);          // GOP 大小
    av_dict_set(&codec_options, "keyint_min", "30", 0); // 最小关键帧间隔

    // 其他优化
    av_dict_set(&codec_options, "bf", "0", 0);           // 不使用 B 帧
    av_dict_set(&codec_options, "refs", "1", 0);         // 参考帧数量
    av_dict_set(&codec_options, "sc_threshold", "0", 0); // 场景切换检测

    // 码率控制
    av_dict_set(&codec_options, "crf", "23", 0);     // 恒定质量
    av_dict_set(&codec_options, "maxrate", "4M", 0); // 最大码率
    av_dict_set(&codec_options, "bufsize", "8M", 0); // 缓冲区大小

    // open video encoder
    ret = avcodec_open2(codec_ctx, codec, &codec_options);
    if (ret < 0)
    {
        printf("Could not open video encoder!\n");
        exit(1);
    }
}

//
VideoResult video_net_encoder_open(VideoNetEncoderContext *ctx)
{
#if LIBAVCODEC_VERSION_INT < AV_VERSION_INT(58, 9, 100)
    av_register_all();
#endif
    avformat_network_init();

    int ret;

    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

    set_codec_params(ctx->ofmt_ctx, ctx->codec_ctx, ctx->encoder_config.width, ctx->encoder_config.height, ctx->encoder_config.frame_rate, ctx->encoder_config.bit_rate);
    initialize_codec_stream(ctx->out_stream, ctx->codec_ctx, ctx->codec);
    ctx->is_codec_opened = 1;

    ctx->out_stream->codecpar->extradata = ctx->codec_ctx->extradata;
    ctx->out_stream->codecpar->extradata_size = ctx->codec_ctx->extradata_size;

    ctx->ofmt_ctx->audio_codec_id = AV_CODEC_ID_NONE;

    av_dump_format(ctx->ofmt_ctx, 0, "rtmp://localhost:1935/live/stream123", 1);
    ret = avformat_write_header(ctx->ofmt_ctx, nullptr);
    if (ret < 0)
    {
        printf("Could not write header!\n");
        exit(1);
    }

    ctx->is_opened = 1;

    // 创建多线程
    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (pthread_create(&ctx->worker_threads[i], NULL, encoder_worker_thread, ctx) != 0)
        {
            // 创建失败，停止已创建的线程
            ctx->is_opened = 0;
            for (int j = 0; j < i; j++)
            {
                pthread_join(ctx->worker_threads[j], NULL);
            }
            return VIDEO_ERROR_ALLOC_FAILED;
        }
    }
    printf("Encoder module started with %d worker threads\n", ctx->worker_count);

    return VIDEO_SUCCESS;
}

int video_net_encoder_close(VideoNetEncoderContext *ctx)
{
    if (!ctx)
    {
        printf("video_net_encoder_close: invalid ctx (NULL)\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // ===================== 第一步：先停工作线程（核心不变，避免资源竞争） =====================
    ctx->is_opened = 0;
    if (ctx->worker_threads && ctx->worker_count > 0)
    {
        for (int i = 0; i < ctx->worker_count; i++)
        {
            if (ctx->worker_threads[i] != 0)
            {
                pthread_join(ctx->worker_threads[i], NULL);
                ctx->worker_threads[i] = 0;
            }
        }
        free(ctx->worker_threads);
        // ctx->worker_threads = NULL;
        ctx->worker_count = 0;
    }

    // ===================== 第二步：释放FFmpeg封装格式资源（规范不变，防IO双重释放） =====================
    if (ctx->ofmt_ctx)
    {
        av_write_trailer(ctx->ofmt_ctx);
        if (ctx->ofmt_ctx->pb)
        {
            avio_close(ctx->ofmt_ctx->pb);
            ctx->ofmt_ctx->pb = NULL;
        }
        avformat_free_context(ctx->ofmt_ctx);
        ctx->ofmt_ctx = NULL;
    }

    if (ctx->codec_ctx)
    {
        av_free(ctx->codec_ctx);
        ctx->codec_ctx = NULL;
        ctx->is_codec_opened = 0;
    }

    printf("video_net_encoder_close: all resources released successfully\n");
    return VIDEO_SUCCESS;
}

VideoResult video_net_encoder_destory(VideoNetEncoderContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    video_net_encoder_close(ctx);

    return VIDEO_SUCCESS;
}

int video_net_encoder_is_opened(VideoNetEncoderContext *ctx)
{
    return ctx && ctx->is_opened;
}

VideoResult video_net_encoder_encode_frame(VideoNetEncoderContext *ctx, AVFrame *frame, AVPacket ***packets, int *packet_count)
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
        printf("avcodec_send_frame 失败！\n");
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
            video_net_encoder_free_packets(packet_list, count);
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
            video_net_encoder_free_packets(packet_list, count);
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
                video_net_encoder_free_packets(packet_list, count);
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
int video_net_encoder_get_width(const VideoNetEncoderContext *ctx)
{
    return ctx && ctx->codec_ctx ? ctx->codec_ctx->width : 0;
}

int video_net_encoder_get_height(const VideoNetEncoderContext *ctx)
{
    return ctx && ctx->codec_ctx ? ctx->codec_ctx->height : 0;
}

AVRational video_net_encoder_get_timebase(const VideoNetEncoderContext *ctx)
{
    AVRational default_timebase = {1, 90000};
    return ctx && ctx->codec_ctx ? ctx->codec_ctx->time_base : default_timebase;
}

// 资源管理
void video_net_encoder_free_packets(AVPacket **packets, int packet_count)
{
    if (!packets)
    {
        return;
    }

    for (int i = 0; i < packet_count; i++)
    {
        if (packets[i])
        {
            av_packet_free(&packets[i]);
        }
    }

    free(packets);
}

VideoResult video_net_encoder_set_buffers(VideoNetEncoderContext *ctx, PipelineBuffer *input, PipelineBuffer *output)
{
    if (!ctx || !input || !output)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->input_buffer = input;
    ctx->output_buffer = output;

    return VIDEO_SUCCESS;
}