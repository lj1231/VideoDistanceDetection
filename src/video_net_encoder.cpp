// video_encoder.c
#include "video_net_encoder.h"
// #include "stream_publisher.h"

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

struct VideoNetEncoderContext
{
    // 工作线程
    pthread_t worker_threads[8]; // 最多8个处理线程
    int worker_count;

    PipelineBuffer *input_buffer;
    PipelineBuffer *output_buffer;

    AVFormatContext *ofmt_ctx = NULL;
    AVCodecContext *codec_ctx = NULL;
    AVCodec *codec = NULL;
    AVStream *out_stream = NULL;

    VideoEncoderConfig config;

    // 统计
    long long processed_frames;
    long long failed_frames;
    pthread_mutex_t stats_mutex;
    int is_opened;

    // fabu
    // StreamPublisherContext *publisher;
};

//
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

int video_net_encoder_init(VideoNetEncoderContext *ctx, const VideoEncoderConfig *config)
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

VideoResult video_net_encoder_destory(VideoNetEncoderContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // stream_publisher_write_trailer(ctx->publisher);
    // stream_publisher_destroy(ctx->publisher);

    video_net_encoder_close(ctx);
    free(ctx);

    return VIDEO_SUCCESS;
}

void encode_image_frame(VideoNetEncoderContext *ctx, ImageFrame *frame)
{
    printf("Encoder worker receive\n");
    static int64_t start_timestamp = -1;

    if (!frame->avframe)
    {
        return;
    }

    static int64_t frame_count = 0;
    frame_count++;

    // 使用图像自带的时间戳
    if (start_timestamp == -1 && frame->timestamp > 0)
    {
        start_timestamp = frame->timestamp;
        printf("First frame timestamp: %lld\n", start_timestamp);
    }

    // 将图像时间戳转换为编码器时间基
    if (frame->timestamp > 0)
    {
        frame->avframe->pts = (frame->timestamp - start_timestamp) * 90; // 毫秒转90kHz
    }
    else
    {
        // 备用方案：如果没有时间戳，使用帧计数
        static int64_t frame_count = 0;
        frame->avframe->pts = frame_count * 90000 / ctx->config.frame_rate; // 5fps = 每帧18000
        frame_count++;
    }

    printf("Using image timestamp: raw=%lld, converted_pts=%lld\n",
           frame->timestamp, frame->avframe->pts);

    int ret = video_net_encoder_encode_frame(ctx, frame->avframe, &frame->packets, &frame->packet_count);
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

void print_avframe_info(const char *tag, const AVFrame *avframe)
{
    if (!avframe)
    {
        printf("%s: AVFrame is NULL\n", tag);
        return;
    }

    printf("\n======= %s AVFrame Info =======\n", tag);

    // 基础信息
    printf("📊 Basic Information:\n");
    printf("  - Format: %d (%s)\n",
           avframe->format,
           av_get_pix_fmt_name((AVPixelFormat)avframe->format));
    printf("  - Width: %d, Height: %d\n", avframe->width, avframe->height);
    printf("  - Channels: %d\n", avframe->channels);
    printf("  - Sample Rate: %d\n", avframe->sample_rate);
    printf("  - Nb_samples: %d\n", avframe->nb_samples);

    // 时间戳信息
    printf("⏰ Timestamp Information:\n");
    printf("  - PTS: %lld\n", avframe->pts);
    printf("  - DTS: %lld\n", avframe->pkt_dts);
    printf("  - Duration: %lld\n", avframe->pkt_duration);
    // printf("  - Timebase: %d/%d\n",
    //        avframe->time_base.num, avframe->time_base.den);

    // 图像特定信息
    if (avframe->width > 0 && avframe->height > 0)
    {
        printf("🖼️ Image Specific:\n");
        printf("  - Keyframe: %s\n", avframe->key_frame ? "Yes" : "No");
        printf("  - Pict Type: %c\n",
               avframe->pict_type == AV_PICTURE_TYPE_I ? 'I' : avframe->pict_type == AV_PICTURE_TYPE_P ? 'P'
                                                           : avframe->pict_type == AV_PICTURE_TYPE_B   ? 'B'
                                                                                                       : '?');
        printf("  - Quality: %d\n", avframe->quality);
        printf("  - Interlaced: %s\n",
               avframe->interlaced_frame ? "Yes" : "No");
        printf("  - Top Field First: %s\n",
               avframe->top_field_first ? "Yes" : "No");
    }

    // 音频特定信息
    if (avframe->nb_samples > 0)
    {
        printf("🎵 Audio Specific:\n");
        printf("  - Channel Layout: 0x%" PRIx64 "\n", avframe->channel_layout);
        printf("  - Sample Format: %d\n", avframe->format);
    }

    // 数据指针和行大小
    printf("📦 Data Information:\n");
    printf("  - Data pointers: [");
    for (int i = 0; i < AV_NUM_DATA_POINTERS; i++)
    {
        printf("%s%p", i > 0 ? ", " : "", avframe->data[i]);
    }
    printf("]\n");

    printf("  - Line sizes: [");
    for (int i = 0; i < AV_NUM_DATA_POINTERS; i++)
    {
        printf("%s%d", i > 0 ? ", " : "", avframe->linesize[i]);
    }
    printf("]\n");

    // 缓冲区信息
    printf("🛡️ Buffer Information:\n");
    printf("  - Buf pointers: [");
    for (int i = 0; i < AV_NUM_DATA_POINTERS; i++)
    {
        printf("%s%p", i > 0 ? ", " : "",
               avframe->buf[i] ? (void *)avframe->buf[i] : NULL);
    }
    printf("]\n");

    // 扩展数据
    printf("🔧 Extended Information:\n");
    printf("  - Extended Data: %p\n", avframe->extended_data);
    printf("  - Side Data Count: %d\n", avframe->nb_side_data);

    // 色彩信息
    printf("🎨 Color Information:\n");
    printf("  - Color Range: %d\n", avframe->color_range);
    printf("  - Color Primaries: %d\n", avframe->color_primaries);
    printf("  - Color Transfer: %d\n", avframe->color_trc);
    printf("  - Color Space: %d\n", avframe->colorspace);

    // 元数据
    printf("🏷️ Metadata:\n");
    if (avframe->metadata)
    {
        AVDictionaryEntry *tag = NULL;
        while ((tag = av_dict_get(avframe->metadata, "", tag, AV_DICT_IGNORE_SUFFIX)))
        {
            printf("  - %s: %s\n", tag->key, tag->value);
        }
    }
    else
    {
        printf("  - No metadata\n");
    }

    // 数据大小估算
    size_t estimated_size = 0;
    if (avframe->width > 0 && avframe->height > 0)
    {
        const AVPixFmtDescriptor *desc = av_pix_fmt_desc_get((AVPixelFormat)avframe->format);
        if (desc)
        {
            for (int i = 0; i < desc->nb_components; i++)
            {
                int plane = desc->comp[i].plane;
                if (plane >= 0 && plane < AV_NUM_DATA_POINTERS && avframe->data[plane])
                {
                    estimated_size += avframe->linesize[plane] * avframe->height;
                }
            }
        }
    }
    printf("💾 Estimated Data Size: %zu bytes\n", estimated_size);

    printf("======= End AVFrame Info =======\n\n");
}

// 处理工作线程
void *encoder_worker_thread(void *arg)
{
    VideoNetEncoderContext *ctx = (VideoNetEncoderContext *)arg;
    int thread_id = *(int *)arg; // 简化处理，实际应该传递线程ID

    printf("Encoder worker thread %d started\n", thread_id);

    while (ctx->is_opened)
    {
        ImageFrame frame;

        // 从输入缓冲区获取帧
        if (buffer_pop(ctx->input_buffer, &frame) == 0)
        {
            // 编码图像帧
            // encode_image_frame(ctx, &frame);
            frame.avframe->pts += av_rescale_q(1, ctx->codec_ctx->time_base, ctx->out_stream->time_base);
            write_frame(ctx->codec_ctx, ctx->ofmt_ctx, frame.avframe);
        }
        // else
        // {
        //     usleep(1000);
        // }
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
    codec_ctx->gop_size = 12;
    codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;
    codec_ctx->framerate = dst_fps;
    codec_ctx->time_base = av_inv_q(dst_fps);
    codec_ctx->bit_rate = bitrate;
    if (fctx->oformat->flags & AVFMT_GLOBALHEADER)
    {
        codec_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
}

void initialize_avformat_context(AVFormatContext *&fctx, const char *format_name)
{
    int ret = avformat_alloc_output_context2(&fctx, nullptr, format_name, nullptr);
    if (ret < 0)
    {
        printf("Could not allocate output format context!\n");
        exit(1);
    }
}

AVFrame *allocate_frame_buffer(AVCodecContext *codec_ctx, double width, double height)
{
    AVFrame *frame = av_frame_alloc();
    int i = av_image_get_buffer_size(codec_ctx->pix_fmt, width, height, 1);
    uint8_t *framebuf = new uint8_t[i];

    av_image_fill_arrays(frame->data, frame->linesize, framebuf, codec_ctx->pix_fmt, width, height, 1);
    frame->width = width;
    frame->height = height;
    frame->format = static_cast<int>(codec_ctx->pix_fmt);

    return frame;
}

void initialize_codec_stream(AVStream *&stream, AVCodecContext *&codec_ctx, AVCodec *&codec)
{
    int ret = avcodec_parameters_from_context(stream->codecpar, codec_ctx);
    if (ret < 0)
    {
        printf("Could not initialize stream codec parameters!\n");
        exit(1);
    }

    AVDictionary *codec_options = nullptr;
    // av_dict_set(&codec_options, "profile", "high", 0);
    av_dict_set(&codec_options, "profile", "high444", 0);
    av_dict_set(&codec_options, "preset", "superfast", 0);
    av_dict_set(&codec_options, "tune", "zerolatency", 0);

    // open video encoder
    ret = avcodec_open2(codec_ctx, codec, &codec_options);
    if (ret < 0)
    {
        printf("Could not open video encoder!\n");
        exit(1);
    }
}

void initialize_io_context(AVFormatContext *&fctx, const char *output)
{
  if (!(fctx->oformat->flags & AVFMT_NOFILE))
  {
    int ret = avio_open2(&fctx->pb, output, AVIO_FLAG_WRITE, nullptr, nullptr);
    if (ret < 0)
    {
      printf("Could not open output IO context!\n");
      exit(1);
    }
  }
}

//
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

    initialize_avformat_context(ctx->ofmt_ctx, "flv");
    // initialize_io_context(ctx->ofmt_ctx, "rtmp://122.51.125.235:1935/live/stream123");
    initialize_io_context(ctx->ofmt_ctx, "rtmp://localhost:1935/live/camera");


    // ctx->codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    ctx->codec = avcodec_find_encoder_by_name("libx264");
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

    set_codec_params(ctx->ofmt_ctx, ctx->codec_ctx, ctx->config.width, ctx->config.height, ctx->config.frame_rate, ctx->config.bit_rate);
    initialize_codec_stream(ctx->out_stream, ctx->codec_ctx, ctx->codec);
    ctx->out_stream->codecpar->extradata = ctx->codec_ctx->extradata;
    ctx->out_stream->codecpar->extradata_size = ctx->codec_ctx->extradata_size;


    // av_dump_format(ctx->ofmt_ctx, 0, "rtmp://122.51.125.235:1935/live/stream123", 1);
    av_dump_format(ctx->ofmt_ctx, 0, "rtmp://localhost:1935/live/camera", 1);

    // AVFrame *frame = allocate_frame_buffer(ctx->codec_ctx, ctx->config.width, ctx->config.height);
    int ret = avformat_write_header(ctx->ofmt_ctx, nullptr);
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

//
VideoResult video_net_encoder_open_new(VideoNetEncoderContext *ctx)
{
    if (!ctx || !ctx->input_buffer)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->is_opened)
    {
        return VIDEO_SUCCESS;
    }

    avformat_network_init();

    const AVCodec *codec = NULL;

    // 关键：使用编码格式 ID 来查找编码器，而不是具体的编码器名称
    // 这样会自动选择系统中可用的任何 H.264 编码器
    // codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    codec = avcodec_find_encoder_by_name("libx264");
    if (!codec)
    {
        fprintf(stderr, "错误: 找不到任何 H.264 编码器！\n");
        // video_log(LOG_LEVEL_ERROR, "找不到 H.264 编码器");
        return VIDEO_ERROR_INVALID_PARAM; // 返回一个明确的错误码
    }

    // video_log(LOG_LEVEL_INFO, "找到 H.264 编码器: %s", codec->name);

    ctx->codec_ctx = avcodec_alloc_context3(codec);
    if (!ctx->codec_ctx)
    {
        // video_log(LOG_LEVEL_ERROR, "无法分配编码器上下文");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    // 配置编码器参数
    ctx->codec_ctx->width = ctx->config.width;
    ctx->codec_ctx->height = ctx->config.height;
    ctx->codec_ctx->pix_fmt = (AVPixelFormat)ctx->config.pixel_format; // 确保是 YUV420P 等通用格式
    ctx->codec_ctx->time_base = (AVRational){1, 90000};
    ctx->codec_ctx->framerate = (AVRational){ctx->config.frame_rate, 1};
    ctx->codec_ctx->bit_rate = ctx->config.bit_rate;
    ctx->codec_ctx->gop_size = ctx->config.gop_size;
    ctx->codec_ctx->max_b_frames = ctx->config.max_b_frames;

    // 关键：移除对 libx264 特定选项的设置
    // "preset" 和 "tune" 是 libx264 的私有选项，其他编码器可能不支持，会导致打开失败
    // if (codec->id == AV_CODEC_ID_H264) {
    //     av_opt_set(ctx->codec_ctx->priv_data, "preset", ctx->config.preset, 0);
    //     av_opt_set(ctx->codec_ctx->priv_data, "tune", ctx->config.tune, 0);
    // }

    // 打开编码器
    int ret = avcodec_open2(ctx->codec_ctx, codec, NULL);
    if (ret < 0)
    {
        char err_buf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, err_buf, sizeof(err_buf));
        // video_log(LOG_LEVEL_ERROR, "无法打开编码器: %s", err_buf);
        avcodec_free_context(&ctx->codec_ctx); // 失败时释放已分配的资源
        return VIDEO_ERROR_OPEN_FAILED;
    }

    // 创建多线程（这部分保持不变）
    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (pthread_create(&ctx->worker_threads[i], NULL, encoder_worker_thread, ctx) != 0)
        {
            // video_log(LOG_LEVEL_ERROR, "创建 worker 线程失败");
            // 创建失败，清理
            ctx->is_opened = 0;
            for (int j = 0; j < i; j++)
            {
                pthread_join(ctx->worker_threads[j], NULL);
            }
            avcodec_free_context(&ctx->codec_ctx);
            return VIDEO_ERROR_ALLOC_FAILED;
        }
    }
    printf("编码器模块启动，使用 %d 个 worker 线程\n", ctx->worker_count);

    ctx->is_opened = 1;
    // video_log(LOG_LEVEL_INFO, "视频编码器已打开: %s, %dx%d",
    //           codec->name, ctx->config.width, ctx->config.height);

    return VIDEO_SUCCESS;
}

int video_net_encoder_close(VideoNetEncoderContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }


    av_write_trailer(ctx->ofmt_ctx);


    if (ctx->codec_ctx)
    {
        // avcodec_close(ctx->codec_ctx);
        avcodec_free_context(&ctx->codec_ctx);
        ctx->codec_ctx = NULL;
    }

    avio_close(ctx->ofmt_ctx->pb);
    avformat_free_context(ctx->ofmt_ctx);

    ctx->is_opened = 0;
    return VIDEO_SUCCESS;
}

int video_net_encoder_is_opened(VideoNetEncoderContext *ctx)
{
    return ctx && ctx->is_opened;
}

//
VideoResult video_net_encoder_send_frame(VideoNetEncoderContext *ctx, AVFrame *frame)
{
}
VideoResult video_net_encoder_receive_packet(VideoNetEncoderContext *ctx, AVPacket **packet)
{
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
        // printf("avcodec_send_frame 失败！ret=%d, err=%s\n", ret, av_err2str(ret));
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

VideoResult video_net_encoder_encode_frame_new(VideoNetEncoderContext *ctx, AVFrame *frame, AVPacket ***packets, int *packet_count)
{
    if (!ctx || !packets || !packet_count)
    {
        printf("错误：无效参数（ctx/packets/packet_count 为 NULL）\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (!ctx->is_opened)
    {
        printf("错误：编码器未打开！\n");
        return VIDEO_ERROR_OPEN_FAILED;
    }

    if (!ctx->codec_ctx)
    {
        printf("错误：编码器上下文为空！\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 校验 AVFrame 有效性（之前补充的关键校验，保留）
    if (!frame || frame->data[0] == NULL)
    {
        printf("错误：输入帧为空或数据无效！\n");
        return VIDEO_ERROR_INVALID_PARAM;
    }
    if (frame->format != ctx->codec_ctx->pix_fmt ||
        frame->width != ctx->codec_ctx->width ||
        frame->height != ctx->codec_ctx->height)
    {
        printf("错误：帧参数不匹配！编码器[fmt=%d, %dx%d]，帧[fmt=%d, %dx%d]\n",
               ctx->codec_ctx->pix_fmt, ctx->codec_ctx->width, ctx->codec_ctx->height,
               frame->format, frame->width, frame->height);
        return VIDEO_ERROR_INVALID_PARAM;
    }
    // 修复 PTS 为负的问题
    if (frame->pts < 0)
    {
        static int64_t pts = 0;
        // 按编码器时间基和帧率计算 PTS（确保递增）
        frame->pts = pts;
        pts += ctx->codec_ctx->time_base.den / (ctx->codec_ctx->time_base.num * ctx->codec_ctx->framerate.num);
        printf("警告：PTS 为负，自动分配 PTS=%lld\n", frame->pts);
    }

    *packets = NULL;
    *packet_count = 0;

    // 1. 发送帧到编码器
    int ret_send = avcodec_send_frame(ctx->codec_ctx, frame);
    if (ret_send < 0)
    {
        // printf("avcodec_send_frame 失败！ret=%d, err=%s\n", ret_send, av_err2str(ret_send));
        return VIDEO_ERROR_ENCODE_FAILED;
    }
    printf("avcodec_send_frame 成功，ret=%d\n", ret_send);

    AVPacket **packet_list = NULL;
    int count = 0;
    int capacity = 10;

    // 分配包列表内存
    packet_list = (AVPacket **)calloc(capacity, sizeof(AVPacket *));
    if (!packet_list)
    {
        printf("错误：分配 packet_list 失败！\n");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    // 2. 循环接收编码包（核心修改部分）
    while (1)
    {
        AVPacket *packet = av_packet_alloc();
        if (!packet)
        {
            video_net_encoder_free_packets(packet_list, count);
            printf("错误：分配 AVPacket 失败！\n");
            return VIDEO_ERROR_ALLOC_FAILED;
        }

        int ret_recv = avcodec_receive_packet(ctx->codec_ctx, packet);
        if (ret_recv == 0)
        {
            // 成功接收一个包：添加到列表，动态扩容
            if (count >= capacity)
            {
                capacity *= 2;
                AVPacket **new_list = (AVPacket **)realloc(packet_list, capacity * sizeof(AVPacket *));
                if (!new_list)
                {
                    av_packet_free(&packet);
                    video_net_encoder_free_packets(packet_list, count);
                    printf("错误：扩容 packet_list 失败！\n");
                    return VIDEO_ERROR_ALLOC_FAILED;
                }
                packet_list = new_list;
            }
            packet_list[count++] = packet;
            printf("成功接收 1 个编码包，当前累计 %d 个\n", count);
        }
        else if (ret_recv == AVERROR(EAGAIN))
        {
            // 关键修复：EAGAIN 是「暂时无包」，不是错误，释放空包后退出接收循环（继续后续流程）
            av_packet_free(&packet);
            printf("提示：当前无包可接收（EAGAIN），需发送更多帧\n");
            break; // 退出接收循环，不是退出整个函数
        }
        else if (ret_recv == AVERROR_EOF)
        {
            // 编码器结束，释放空包，退出接收循环
            av_packet_free(&packet);
            printf("提示：编码器已结束（EOF）\n");
            break;
        }
        else
        {
            // 真正的错误：释放资源，返回错误码
            av_packet_free(&packet);
            video_net_encoder_free_packets(packet_list, count);
            // printf("avcodec_receive_packet 失败！ret=%d, err=%s\n", ret_recv, av_err2str(ret_recv));
            return VIDEO_ERROR_ENCODE_FAILED;
        }
    }

    // 3. 输出结果
    *packets = packet_list;
    *packet_count = count;
    printf("本次编码完成：共输出 %d 个包\n", count);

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