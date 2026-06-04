// video_net_encoder.cpp
#include "video_net_encoder.h"
#include <chrono>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <inttypes.h>

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>
#include <libavutil/pixdesc.h>
#include <libavutil/log.h>
}

// 推流地址
static const char *server_addr = "rtmp://124.222.152.82:1935/live/stream123";


static int64_t latency_mono_time_us_encoder(void)
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

static double latency_ms_encoder(int64_t us)
{
    return (double)us / 1000.0;
}

static void print_ffmpeg_error(const char *prefix, int err)
{
    char errbuf[256] = {0};
    av_strerror(err, errbuf, sizeof(errbuf));
    printf("%s: %s\n", prefix, errbuf);
}

VideoNetEncoderContext *video_net_encoder_create(int worker_count)
{
    VideoNetEncoderContext *ctx = (VideoNetEncoderContext *)calloc(1, sizeof(VideoNetEncoderContext));
    if (!ctx)
    {
        return NULL;
    }

    if (worker_count <= 0)
    {
        worker_count = 1;
    }

    // 一个 AVCodecContext 不建议多个线程同时 send_frame / receive_packet。
    // 当前固定强制单编码线程，避免 PTS/DTS 乱序。
    if (worker_count > 1)
    {
        printf("[encoder] warning: force worker_count = 1 because one AVCodecContext is not safe for multi-worker encoding\n");
        worker_count = 1;
    }

    ctx->frame_index = 0;

    memset(ctx->worker_threads, 0, sizeof(ctx->worker_threads));
    ctx->worker_count = worker_count;

    ctx->input_buffer = NULL;
    ctx->output_buffer = NULL;

    ctx->codec = NULL;
    ctx->codec_ctx = NULL;
    ctx->out_stream = NULL;
    ctx->ofmt_ctx = NULL;

    ctx->processed_frames = 0;
    ctx->failed_frames = 0;
    pthread_mutex_init(&ctx->stats_mutex, NULL);

    ctx->is_opened = 0;
    ctx->is_codec_opened = 0;

    return ctx;
}

int video_net_encoder_init(VideoNetEncoderContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    avformat_network_init();

    ctx->encoder_config = encoder_params_config_load("../../../config/encoder_config.txt");

    printf("[encoder_config] width=%d height=%d fps=%d bitrate=%d\n",
           ctx->encoder_config.width,
           ctx->encoder_config.height,
           ctx->encoder_config.frame_rate,
           ctx->encoder_config.bit_rate);

    if (ctx->encoder_config.width <= 0 ||
        ctx->encoder_config.height <= 0 ||
        ctx->encoder_config.frame_rate <= 0 ||
        ctx->encoder_config.bit_rate <= 0)
    {
        printf("[encoder_config] invalid encoder config, please check ../../../config/encoder_config.txt\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    int ret = avformat_alloc_output_context2(&ctx->ofmt_ctx, NULL, "flv", server_addr);
    if (ret < 0 || !ctx->ofmt_ctx)
    {
        print_ffmpeg_error("Could not allocate output format context", ret);
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->codec = avcodec_find_encoder_by_name("h264_rkmpp");
    if (!ctx->codec)
    {
        printf("Cannot find encoder: h264_rkmpp\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->out_stream = avformat_new_stream(ctx->ofmt_ctx, ctx->codec);
    if (!ctx->out_stream)
    {
        printf("Could not create output stream\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->codec_ctx = avcodec_alloc_context3(ctx->codec);
    if (!ctx->codec_ctx)
    {
        printf("Cannot allocate encoder context\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    if (!(ctx->ofmt_ctx->oformat->flags & AVFMT_NOFILE))
    {
        ret = avio_open2(&ctx->ofmt_ctx->pb, server_addr, AVIO_FLAG_WRITE, NULL, NULL);
        if (ret < 0)
        {
            print_ffmpeg_error("Could not open output IO context", ret);
            return VIDEO_ERROR_OPEN_FAILED;
        }
    }

    return VIDEO_SUCCESS;
}

// 设置视频编码器参数
static void set_codec_params(AVFormatContext *fctx,
                             AVCodecContext *codec_ctx,
                             int width,
                             int height,
                             int fps,
                             int bitrate)
{
    AVRational dst_fps = {fps, 1};

    codec_ctx->codec_tag = 0;
    codec_ctx->codec_id = AV_CODEC_ID_H264;
    codec_ctx->codec_type = AVMEDIA_TYPE_VIDEO;

    codec_ctx->width = width;
    codec_ctx->height = height;

    codec_ctx->framerate = dst_fps;
    codec_ctx->time_base = av_inv_q(dst_fps);

    codec_ctx->gop_size = fps * 2;
    codec_ctx->keyint_min = fps;
    codec_ctx->max_b_frames = 0;

    // 之前浏览器能解出第一帧，说明当前 YUV420P 基本可用。
    // 如果 h264_rkmpp 后续提示 pixel format 不支持，再改为 AV_PIX_FMT_NV12。
    codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;

    codec_ctx->bit_rate = bitrate;
    codec_ctx->rc_buffer_size = bitrate;
    codec_ctx->rc_max_rate = bitrate * 12 / 10;
    codec_ctx->rc_min_rate = bitrate * 8 / 10;

    codec_ctx->qmin = 10;
    codec_ctx->qmax = 51;
    codec_ctx->qcompress = 0.6;

    // 1920x1080 推荐至少 H264 level 4.0。
    codec_ctx->profile = FF_PROFILE_H264_BASELINE;
    codec_ctx->level = 40;

    codec_ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
    codec_ctx->flags2 |= AV_CODEC_FLAG2_FAST;

    if (fctx->oformat->flags & AVFMT_GLOBALHEADER)
    {
        codec_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
}

static int initialize_codec_stream(AVStream *stream,
                                   AVCodecContext *codec_ctx,
                                   const AVCodec *codec)
{
    AVDictionary *codec_options = NULL;

    // h264_rkmpp 不一定支持 x264 的 preset/tune/crf。
    // 这里尽量少传私有参数，避免无效参数干扰。
    av_dict_set(&codec_options, "profile", "baseline", 0);
    av_dict_set(&codec_options, "level", "4.0", 0);

    int ret = avcodec_open2(codec_ctx, codec, &codec_options);

    if (codec_options)
    {
        AVDictionaryEntry *t = NULL;
        while ((t = av_dict_get(codec_options, "", t, AV_DICT_IGNORE_SUFFIX)))
        {
            printf("[encoder] unused codec option: %s=%s\n", t->key, t->value);
        }
        av_dict_free(&codec_options);
    }

    if (ret < 0)
    {
        print_ffmpeg_error("Could not open video encoder", ret);
        return VIDEO_ERROR_OPEN_FAILED;
    }

    ret = avcodec_parameters_from_context(stream->codecpar, codec_ctx);
    if (ret < 0)
    {
        print_ffmpeg_error("Could not initialize stream codec parameters", ret);
        return VIDEO_ERROR_INVALID_PARAM;
    }

    return VIDEO_SUCCESS;
}

static void write_encoded_frame(VideoNetEncoderContext *ctx, AVFrame *frame)
{
    int ret = avcodec_send_frame(ctx->codec_ctx, frame);
    if (ret < 0)
    {
        print_ffmpeg_error("Error sending frame to codec context", ret);

        pthread_mutex_lock(&ctx->stats_mutex);
        ctx->failed_frames++;
        pthread_mutex_unlock(&ctx->stats_mutex);

        return;
    }

    while (1)
    {
        AVPacket *pkt = av_packet_alloc();
        if (!pkt)
        {
            printf("Could not allocate AVPacket\n");

            pthread_mutex_lock(&ctx->stats_mutex);
            ctx->failed_frames++;
            pthread_mutex_unlock(&ctx->stats_mutex);

            return;
        }

        ret = avcodec_receive_packet(ctx->codec_ctx, pkt);

        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
        {
            av_packet_free(&pkt);
            break;
        }

        if (ret < 0)
        {
            print_ffmpeg_error("Error receiving packet from codec context", ret);
            av_packet_free(&pkt);

            pthread_mutex_lock(&ctx->stats_mutex);
            ctx->failed_frames++;
            pthread_mutex_unlock(&ctx->stats_mutex);

            break;
        }

        pkt->stream_index = ctx->out_stream->index;

        // 关键修复：编码器时间基 -> FLV stream 时间基
        av_packet_rescale_ts(
            pkt,
            ctx->codec_ctx->time_base,
            ctx->out_stream->time_base
        );

        if (pkt->pts == AV_NOPTS_VALUE)
        {
            pkt->pts = pkt->dts;
        }

        if (pkt->dts == AV_NOPTS_VALUE)
        {
            pkt->dts = pkt->pts;
        }

        ret = av_interleaved_write_frame(ctx->ofmt_ctx, pkt);
        if (ret < 0)
        {
            print_ffmpeg_error("Error writing packet to output", ret);

            pthread_mutex_lock(&ctx->stats_mutex);
            ctx->failed_frames++;
            pthread_mutex_unlock(&ctx->stats_mutex);
        }
        else
        {
            pthread_mutex_lock(&ctx->stats_mutex);
            ctx->processed_frames++;
            pthread_mutex_unlock(&ctx->stats_mutex);
        }

        av_packet_free(&pkt);
    }
}

// 编码工作线程
static void *encoder_worker_thread(void *arg)
{
    VideoNetEncoderContext *ctx = (VideoNetEncoderContext *)arg;

    printf("Encoder worker thread started\n");

    int log_count = 0;

    const int target_fps = ctx->encoder_config.frame_rate > 0 ? ctx->encoder_config.frame_rate : 25;
    const int64_t frame_interval_us = 1000000LL / target_fps;

    int64_t last_encode_us = 0;

    while (ctx->is_opened)
    {
        ImageFrame frame = {0};

        if (buffer_pop(ctx->input_buffer, &frame) != 0)
        {
            if (!ctx->is_opened)
            {
                break;
            }
            usleep(1000);
            continue;
        }

        // 实时策略：编码器只编码最新处理结果，丢弃编码队列里的旧帧。
        ImageFrame latest = frame;
        ImageFrame old_frame;
        memset(&old_frame, 0, sizeof(ImageFrame));
        int dropped_encode = 0;
        while (buffer_try_pop(ctx->input_buffer, &old_frame) == 0)
        {
            image_frame_release(&latest);
            latest = old_frame;
            memset(&old_frame, 0, sizeof(ImageFrame));
            dropped_encode++;
        }
        if (dropped_encode > 0)
        {
            static int log_drop_count = 0;
            if ((++log_drop_count % 30) == 1)
            {
                printf("[encoder] dropped %d old frames before encoding, use latest frame_number=%d\n",
                       dropped_encode, latest.frame_number);
            }
        }
        frame = latest;

        int64_t now_us = latency_mono_time_us_encoder();
        double cap_age_before_encode_ms = frame.timestamp > 0
            ? latency_ms_encoder(now_us - (int64_t)frame.timestamp)
            : -1.0;
        int input_q_after_drain = ctx->input_buffer ? buffer_get_count(ctx->input_buffer) : -1;

        bool should_encode = false;

        if (last_encode_us == 0 || now_us - last_encode_us >= frame_interval_us)
        {
            should_encode = true;
            last_encode_us = now_us;
        }

        if (should_encode && frame.avframe)
        {
            frame.avframe->pts = ctx->frame_index++;

            if (log_count % 60 == 0)
            {
                printf("[encoder] encode frame, pts=%" PRId64 ", target_fps=%d, w=%d, h=%d, fmt=%d\n",
                       frame.avframe->pts,
                       target_fps,
                       frame.avframe->width,
                       frame.avframe->height,
                       frame.avframe->format);
            }
            log_count++;

            int64_t t_write_begin_us = latency_mono_time_us_encoder();
            write_encoded_frame(ctx, frame.avframe);
            int64_t t_write_end_us = latency_mono_time_us_encoder();

            double write_ms = latency_ms_encoder(t_write_end_us - t_write_begin_us);
            double cap_age_after_write_ms = frame.timestamp > 0
                ? latency_ms_encoder(t_write_end_us - (int64_t)frame.timestamp)
                : -1.0;

            static int encoder_latency_log_count = 0;
            encoder_latency_log_count++;
            if ((encoder_latency_log_count % 60) == 0 ||
                dropped_encode > 1 ||
                cap_age_after_write_ms > 500.0 ||
                write_ms > 80.0)
            {
                printf("[LAT][encoder] fn=%d pts=%" PRId64 " dropped=%d in_q_after_drain=%d "
                       "cap_age_before_encode=%.2fms cap_age_after_write=%.2fms write=%.2fms w=%d h=%d\n",
                       frame.frame_number,
                       frame.avframe->pts,
                       dropped_encode,
                       input_q_after_drain,
                       cap_age_before_encode_ms,
                       cap_age_after_write_ms,
                       write_ms,
                       frame.avframe->width,
                       frame.avframe->height);
                fflush(stdout);
            }
        }
        else
        {
            static int encoder_skip_log_count = 0;
            if ((++encoder_skip_log_count % 120) == 1)
            {
                printf("[LAT][encoder][skip] fn=%d dropped=%d should_encode=%d has_avframe=%d cap_age=%.2fms\n",
                       frame.frame_number,
                       dropped_encode,
                       should_encode ? 1 : 0,
                       frame.avframe ? 1 : 0,
                       cap_age_before_encode_ms);
                fflush(stdout);
            }
        }

        image_frame_release(&frame);
    }

    printf("Encoder worker thread stopped\n");
    return NULL;
}

VideoResult video_net_encoder_open(VideoNetEncoderContext *ctx)
{
#if LIBAVCODEC_VERSION_INT < AV_VERSION_INT(58, 9, 100)
    av_register_all();
#endif

    avformat_network_init();

    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

    if (!ctx->ofmt_ctx || !ctx->codec_ctx || !ctx->out_stream || !ctx->codec)
    {
        printf("video_net_encoder_open: encoder context not initialized\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    set_codec_params(
        ctx->ofmt_ctx,
        ctx->codec_ctx,
        ctx->encoder_config.width,
        ctx->encoder_config.height,
        ctx->encoder_config.frame_rate,
        ctx->encoder_config.bit_rate
    );

    // 关键：明确设置输出流时间基，防止浏览器播放时间戳异常
    ctx->out_stream->time_base = ctx->codec_ctx->time_base;
    ctx->out_stream->avg_frame_rate = ctx->codec_ctx->framerate;
    ctx->out_stream->r_frame_rate = ctx->codec_ctx->framerate;

    int ret = initialize_codec_stream(ctx->out_stream, ctx->codec_ctx, ctx->codec);
    if (ret != VIDEO_SUCCESS)
    {
        return (VideoResult)ret;
    }

    ctx->is_codec_opened = 1;
    ctx->ofmt_ctx->audio_codec_id = AV_CODEC_ID_NONE;

    av_dump_format(ctx->ofmt_ctx, 0, server_addr, 1);

    ret = avformat_write_header(ctx->ofmt_ctx, NULL);
    if (ret < 0)
    {
        print_ffmpeg_error("Could not write header", ret);
        return VIDEO_ERROR_OPEN_FAILED;
    }

    ctx->frame_index = 0;
    ctx->processed_frames = 0;
    ctx->failed_frames = 0;

    memset(ctx->worker_threads, 0, sizeof(ctx->worker_threads));

    if (ctx->input_buffer)
    {
        buffer_clear_abort(ctx->input_buffer);
    }
    if (ctx->output_buffer)
    {
        buffer_clear_abort(ctx->output_buffer);
    }

    ctx->is_opened = 1;

    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (pthread_create(&ctx->worker_threads[i], NULL, encoder_worker_thread, ctx) != 0)
        {
            printf("Failed to create encoder worker thread\n");

            ctx->is_opened = 0;

            for (int j = 0; j < i; j++)
            {
                pthread_join(ctx->worker_threads[j], NULL);
                ctx->worker_threads[j] = 0;
            }

            return VIDEO_ERROR_ALLOC_FAILED;
        }
    }

    printf("Encoder module started with %d worker threads\n", ctx->worker_count);

    return VIDEO_SUCCESS;
}

VideoResult video_net_encoder_open_new(VideoNetEncoderContext *ctx)
{
    return video_net_encoder_open(ctx);
}

int video_net_encoder_close(VideoNetEncoderContext *ctx)
{
    if (!ctx)
    {
        printf("video_net_encoder_close: invalid ctx (NULL)\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->is_opened = 0;

    if (ctx->input_buffer)
    {
        buffer_abort(ctx->input_buffer);
    }
    if (ctx->output_buffer)
    {
        buffer_abort(ctx->output_buffer);
    }

    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (ctx->worker_threads[i] != 0)
        {
            pthread_join(ctx->worker_threads[i], NULL);
            ctx->worker_threads[i] = 0;
        }
    }

    if (ctx->ofmt_ctx)
    {
        // 只有真正 open 并且写过 header 后再写 trailer。
        if (ctx->is_codec_opened && ctx->ofmt_ctx->pb)
        {
            av_write_trailer(ctx->ofmt_ctx);
        }

        if (ctx->ofmt_ctx->pb)
        {
            avio_closep(&ctx->ofmt_ctx->pb);
        }

        avformat_free_context(ctx->ofmt_ctx);
        ctx->ofmt_ctx = NULL;
    }

    if (ctx->codec_ctx)
    {
        avcodec_free_context(&ctx->codec_ctx);
        ctx->codec_ctx = NULL;
    }

    ctx->out_stream = NULL;
    ctx->codec = NULL;

    ctx->is_codec_opened = 0;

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

    pthread_mutex_destroy(&ctx->stats_mutex);

    free(ctx);

    return VIDEO_SUCCESS;
}

int video_net_encoder_is_opened(VideoNetEncoderContext *ctx)
{
    return ctx && ctx->is_opened;
}

VideoResult video_net_encoder_send_frame(VideoNetEncoderContext *ctx, AVFrame *frame)
{
    if (!ctx || !frame || !ctx->codec_ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    int ret = avcodec_send_frame(ctx->codec_ctx, frame);
    if (ret < 0)
    {
        print_ffmpeg_error("video_net_encoder_send_frame failed", ret);
        return VIDEO_ERROR_ENCODE_FAILED;
    }

    return VIDEO_SUCCESS;
}

VideoResult video_net_encoder_receive_packet(VideoNetEncoderContext *ctx, AVPacket **packet)
{
    if (!ctx || !packet || !ctx->codec_ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    *packet = av_packet_alloc();
    if (!*packet)
    {
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    int ret = avcodec_receive_packet(ctx->codec_ctx, *packet);

    if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
    {
        av_packet_free(packet);
        return VIDEO_ERROR_ENCODE_FAILED;
    }

    if (ret < 0)
    {
        print_ffmpeg_error("video_net_encoder_receive_packet failed", ret);
        av_packet_free(packet);
        return VIDEO_ERROR_ENCODE_FAILED;
    }

    if (ctx->out_stream)
    {
        (*packet)->stream_index = ctx->out_stream->index;

        av_packet_rescale_ts(
            *packet,
            ctx->codec_ctx->time_base,
            ctx->out_stream->time_base
        );
    }

    return VIDEO_SUCCESS;
}

VideoResult video_net_encoder_encode_frame(VideoNetEncoderContext *ctx,
                                           AVFrame *frame,
                                           AVPacket ***packets,
                                           int *packet_count)
{
    if (!ctx || !frame || !packets || !packet_count)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (!ctx->is_opened)
    {
        return VIDEO_ERROR_OPEN_FAILED;
    }

    if (!ctx->codec_ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    *packets = NULL;
    *packet_count = 0;

    int ret = avcodec_send_frame(ctx->codec_ctx, frame);
    if (ret < 0)
    {
        print_ffmpeg_error("avcodec_send_frame failed", ret);
        return VIDEO_ERROR_ENCODE_FAILED;
    }

    int count = 0;
    int capacity = 10;

    AVPacket **packet_list = (AVPacket **)calloc(capacity, sizeof(AVPacket *));
    if (!packet_list)
    {
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    while (1)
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

        if (ret < 0)
        {
            print_ffmpeg_error("avcodec_receive_packet failed", ret);
            av_packet_free(&packet);
            video_net_encoder_free_packets(packet_list, count);
            return VIDEO_ERROR_ENCODE_FAILED;
        }

        packet->stream_index = ctx->out_stream ? ctx->out_stream->index : 0;

        if (ctx->out_stream)
        {
            av_packet_rescale_ts(
                packet,
                ctx->codec_ctx->time_base,
                ctx->out_stream->time_base
            );
        }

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

VideoResult video_net_encoder_set_buffers(VideoNetEncoderContext *ctx,
                                          PipelineBuffer *input,
                                          PipelineBuffer *output)
{
    if (!ctx || !input || !output)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->input_buffer = input;
    ctx->output_buffer = output;

    return VIDEO_SUCCESS;
}
