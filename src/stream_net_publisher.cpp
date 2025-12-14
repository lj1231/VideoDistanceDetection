// stream_net_publisher.c
#include "stream_net_publisher.h"
#include <sys/time.h>
#include <errno.h>

extern "C"
{
#include <libavformat/avformat.h>
#include <libavutil/time.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>
#include <libavutil/rational.h>
}

// 内部函数声明
static VideoResult setup_output_stream(StreamNetPublisherContext *ctx);
static VideoResult open_output_url(StreamNetPublisherContext *ctx);
static void update_statistics(StreamNetPublisherContext *ctx, AVPacket *packet);
static int64_t get_current_time_ms(void);

// 创建
StreamNetPublisherContext *stream_net_publisher_create(void)
{
    StreamNetPublisherContext *ctx = (StreamNetPublisherContext *)calloc(1, sizeof(StreamNetPublisherContext));
    if (!ctx)
    {
        return NULL;
    }

    ctx->state = PUBLISHER_STATE_DISCONNECTED;
    ctx->header_written = 0;
    ctx->start_pts = AV_NOPTS_VALUE;
    ctx->input_buffer = NULL;
    ctx->worker_count = 1;

    // 初始化统计信息
    memset(&ctx->stats, 0, sizeof(PublisherStats));

    return ctx;
}

// 初始化
VideoResult stream_net_publisher_init(StreamNetPublisherContext *ctx, const StreamPublisherConfig *config)
{
    if (!ctx || !config)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    VideoResult result = video_validate_publisher_config(config);
    if (result != VIDEO_SUCCESS)
    {
        return result;
    }

    memcpy(&ctx->config, config, sizeof(StreamPublisherConfig));
    // video_log(LOG_LEVEL_INFO, "Stream publisher initialized for: %s", config->output_url);

    return VIDEO_SUCCESS;
}

// 销毁
void stream_net_publisher_destroy(StreamNetPublisherContext *ctx)
{
}

// 设置视频参数
VideoResult stream_net_publisher_set_video_params(StreamNetPublisherContext *ctx,
                                                  int width, int height,
                                                  int codec_id, int pixel_format,
                                                  AVRational timebase, int bit_rate)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (width <= 0 || height <= 0)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 分配或重新分配codec_par
    if (ctx->codec_par)
    {
        avcodec_parameters_free(&ctx->codec_par);
    }

    ctx->codec_par = avcodec_parameters_alloc();
    if (!ctx->codec_par)
    {
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    // 设置视频参数
    ctx->codec_par->codec_type = AVMEDIA_TYPE_VIDEO;
    ctx->codec_par->codec_id = (AVCodecID)codec_id;
    ctx->codec_par->width = width;
    ctx->codec_par->height = height;
    ctx->codec_par->format = pixel_format;
    ctx->codec_par->bit_rate = bit_rate;

    // 设置其他必要参数
    ctx->codec_par->codec_tag = 0;
    ctx->codec_par->field_order = AV_FIELD_PROGRESSIVE;

    // 缓存参数
    ctx->input_timebase = timebase;
    ctx->video_params_set = 1;

    // video_log(LOG_LEVEL_INFO, "Video parameters set: %dx%d, codec: %d, format: %d",
    //           width, height, codec_id, pixel_format);

    return VIDEO_SUCCESS;
}

// 连接
VideoResult stream_net_publisher_connect(StreamNetPublisherContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->state == PUBLISHER_STATE_CONNECTED)
    {
        // video_log(LOG_LEVEL_WARN, "Publisher already connected");
        return VIDEO_SUCCESS;
    }

    ctx->state = PUBLISHER_STATE_CONNECTING;
    if (ctx->status_callback)
    {
        ctx->status_callback("Connecting to stream server...", ctx->user_data);
    }

    // 分配输出上下文
    AVFormatContext *format_ctx = NULL;
    int ret = avformat_alloc_output_context2(&format_ctx, NULL,
                                             ctx->config.format,
                                             ctx->config.output_url);
    if (ret < 0 || !format_ctx)
    {
        // video_log(LOG_LEVEL_ERROR, "Cannot create output context for: %s, error: %d",
        //           ctx->config.output_url, ret);
        ctx->state = PUBLISHER_STATE_ERROR;
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    ctx->format_ctx = format_ctx;

    // 打开输出URL
    ret = open_output_url(ctx);
    if (ret != VIDEO_SUCCESS)
    {
        ctx->state = PUBLISHER_STATE_ERROR;
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->state = PUBLISHER_STATE_CONNECTED;
    ctx->stats.start_time = get_current_time_ms();
    if (ctx->status_callback)
    {
        ctx->status_callback("Connected to stream server", ctx->user_data);
    }

    printf("Successfully connected to: %s\n", ctx->config.output_url);

    return VIDEO_SUCCESS;
}

static VideoResult open_output_url(StreamNetPublisherContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 检查是否需要打开文件（非文件输出不需要）
    if (!(ctx->format_ctx->oformat->flags & AVFMT_NOFILE))
    {
        AVDictionary *options = NULL;

        // video_log(LOG_LEVEL_INFO, "Opening output URL: %s, format: %s",
        //           ctx->config.output_url, ctx->format_ctx->oformat->name);

        // 先尝试不使用任何选项
        int ret = avio_open2(&ctx->format_ctx->pb, ctx->config.output_url,
                             AVIO_FLAG_WRITE, NULL, &options);

        // 如果失败，尝试使用选项
        if (ret < 0)
        {
            // video_log(LOG_LEVEL_WARN, "First open attempt failed: %s, trying with options",
            //           av_err2str(ret));

            // 设置超时选项
            if (ctx->config.timeout > 0)
            {
                char timeout_str[32];
                snprintf(timeout_str, sizeof(timeout_str), "%d", ctx->config.timeout);
                av_dict_set(&options, "timeout", timeout_str, 0);
                av_dict_set(&options, "rw_timeout", timeout_str, 0);
            }

            // 设置缓冲区大小
            if (ctx->config.buffer_size > 0)
            {
                char buffer_size_str[32];
                snprintf(buffer_size_str, sizeof(buffer_size_str), "%d", ctx->config.buffer_size);
                av_dict_set(&options, "buffer_size", buffer_size_str, 0);
            }

            ret = avio_open2(&ctx->format_ctx->pb, ctx->config.output_url,
                             AVIO_FLAG_WRITE, NULL, &options);
        }

        av_dict_free(&options);

        if (ret < 0)
        {
            // video_log(LOG_LEVEL_ERROR, "Cannot open output URL: %s, error: %s",
            //           ctx->config.output_url, av_err2str(ret));
            return VIDEO_ERROR_OPEN_FAILED;
        }

        // video_log(LOG_LEVEL_INFO, "Successfully opened output URL");
    }

    return VIDEO_SUCCESS;
}

// 处理工作线程
void *publisher_worker_thread(void *arg)
{
    StreamNetPublisherContext *ctx = (StreamNetPublisherContext *)arg;
    int thread_id = *(int *)arg; // 简化处理，实际应该传递线程ID

    printf("Publisher worker thread %d started\n", thread_id);

    while (ctx->is_opened)
    {
        ImageFrame frame;

        // 从输入缓冲区获取帧
        if (buffer_pop(ctx->input_buffer, &frame) == 0)
        {
            printf("frame  %d\n", frame.frame_number);

            if (frame.packet_count > 0)
            {
                VideoResult ret = stream_net_publisher_write_packets(ctx, frame.packets, frame.packet_count);
                printf("ret: %d\n", ret);

                if (!frame.packets)
                {
                    continue;
                }

                for (int i = 0; i < frame.packet_count; i++)
                {
                    if (frame.packets[i])
                    {
                        av_packet_free(&frame.packets[i]);
                    }
                }

                free(frame.packets);
            }
        }
        // else
        // {
        //     usleep(1000);
        // }
    }

    printf("Publisher worker thread %d stopped\n", thread_id);
    return NULL;
}

VideoResult stream_net_publisher_open(StreamNetPublisherContext *ctx)
{
    VideoResult ret;
    AVRational timebase = {1, 90000}; // 强制使用90kHz时间基
    ret = stream_net_publisher_set_video_params(ctx,
                                                960,                // 宽度
                                                720,                // 高度
                                                AV_CODEC_ID_H264,   // 编码器ID
                                                AV_PIX_FMT_YUV420P, // 像素格式
                                                timebase,           // 时间基
                                                2000000);
    if (ret != VIDEO_SUCCESS)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ret = stream_net_publisher_connect(ctx);
    if (ret != VIDEO_SUCCESS)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ret = stream_net_publisher_write_header(ctx);
    if (ret != VIDEO_SUCCESS)
        return VIDEO_ERROR_INVALID_PARAM;

    // 创建工作线程
    ctx->is_opened = 1;
    for (int i = 0; i < ctx->worker_count; i++)
    {
        if (pthread_create(&ctx->worker_threads[i], NULL, publisher_worker_thread, ctx) != 0)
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

VideoResult stream_net_publisher_close(StreamNetPublisherContext *ctx)
{
    stream_net_publisher_disconnect(ctx);
    stream_net_publisher_write_trailer(ctx);
    ctx->is_opened = 0;

    return VIDEO_SUCCESS;
}

// 断开连接
VideoResult stream_net_publisher_disconnect(StreamNetPublisherContext *ctx)
{
}

// 检查是否连接
int stream_net_publisher_is_connected(const StreamNetPublisherContext *ctx)
{
}

// 获取连接状态
PublisherState stream_net_publisher_get_state(const StreamNetPublisherContext *ctx)
{
}

// 流操作
VideoResult stream_net_publisher_write_header(StreamNetPublisherContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->state != PUBLISHER_STATE_CONNECTED)
    {
        return VIDEO_ERROR_IO_FAILED;
    }

    if (ctx->header_written)
    {
        // video_log(LOG_LEVEL_WARN, "Stream header already written");
        return VIDEO_SUCCESS;
    }

    // 需要先设置视频流参数
    if (!ctx->codec_par)
    {
        // video_log(LOG_LEVEL_ERROR, "Video stream parameters not set");
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 创建输出流
    ctx->video_stream = avformat_new_stream(ctx->format_ctx, NULL);
    if (!ctx->video_stream)
    {
        // video_log(LOG_LEVEL_ERROR, "Cannot create output stream");
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    // 复制编码参数到输出流
    int ret = avcodec_parameters_copy(ctx->video_stream->codecpar, ctx->codec_par);
    if (ret < 0)
    {
        // video_log(LOG_LEVEL_ERROR, "Cannot copy codec parameters, error: %d", ret);
        return VIDEO_ERROR_CODEC_NOT_FOUND;
    }

    // 设置流时间基
    ctx->video_stream->time_base = ctx->input_timebase;

    // 写入头部信息
    ret = avformat_write_header(ctx->format_ctx, NULL);
    if (ret < 0)
    {
        // video_log(LOG_LEVEL_ERROR, "Cannot write stream header, error: %d", ret);
        return VIDEO_ERROR_IO_FAILED;
    }

    ctx->header_written = 1;

    if (ctx->status_callback)
    {
        ctx->status_callback("Stream header written", ctx->user_data);
    }

    // video_log(LOG_LEVEL_INFO, "Stream header written successfully");
    // printf("Stream header written successfully\n");

    return VIDEO_SUCCESS;
}

// 在 stream_net_publisher_write_packet 函数中修复时间戳
VideoResult stream_net_publisher_write_packet(StreamNetPublisherContext *ctx, AVPacket *packet)
{
    if (!ctx || !packet)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->state != PUBLISHER_STATE_CONNECTED)
    {
        return VIDEO_ERROR_IO_FAILED;
    }

    if (!ctx->header_written)
    {
        // video_log(LOG_LEVEL_ERROR, "Stream header not written yet");
        return VIDEO_ERROR_IO_FAILED;
    }

    // 修复时间戳处理
    AVPacket cleaned_packet = {0};
    av_init_packet(&cleaned_packet);

    // 复制包内容但不直接修改原始包
    int ret = av_packet_ref(&cleaned_packet, packet);
    if (ret < 0)
    {
        return VIDEO_ERROR_ALLOC_FAILED;
    }

    // 设置起始时间戳
    if (ctx->start_pts == AV_NOPTS_VALUE)
    {
        ctx->start_pts = cleaned_packet.pts;
        // video_log(LOG_LEVEL_DEBUG, "Start PTS set to: %ld", ctx->start_pts);
    }

    // 重新计算时间戳（从0开始，确保连续性）
    if (cleaned_packet.pts != AV_NOPTS_VALUE)
    {
        cleaned_packet.pts -= ctx->start_pts;
    }
    if (cleaned_packet.dts != AV_NOPTS_VALUE)
    {
        cleaned_packet.dts -= ctx->start_pts;
    }

    // 确保 DTS <= PTS（B帧可能导致DTS>PTS，但FLV不支持B帧）
    if (cleaned_packet.dts != AV_NOPTS_VALUE &&
        cleaned_packet.pts != AV_NOPTS_VALUE &&
        cleaned_packet.dts > cleaned_packet.pts)
    {
        // 对于FLV，强制DTS = PTS
        cleaned_packet.dts = cleaned_packet.pts;
    }

    // 确保时间戳非负
    if (cleaned_packet.pts != AV_NOPTS_VALUE && cleaned_packet.pts < 0)
    {
        cleaned_packet.pts = 0;
    }
    if (cleaned_packet.dts != AV_NOPTS_VALUE && cleaned_packet.dts < 0)
    {
        cleaned_packet.dts = 0;
    }

    // 重新缩放时间戳
    av_packet_rescale_ts(&cleaned_packet, ctx->input_timebase, ctx->video_stream->time_base);

    // 设置流索引
    cleaned_packet.stream_index = ctx->video_stream->index;

    printf("Writing packet: stream_index=%d, pts=%lld, dts=%lld, size=%d\n",
           cleaned_packet.stream_index,
           cleaned_packet.pts,
           cleaned_packet.dts,
           cleaned_packet.size);

    // 写入包***
    ret = av_interleaved_write_frame(ctx->format_ctx, &cleaned_packet);
    if (ret < 0)
    {
        char errbuf[1024];
        av_strerror(ret, errbuf, sizeof(errbuf));
        fprintf(stderr, "Error writing packet: %s (ret=%d)\n", errbuf, ret);

        // 在这里可以添加更多的调试信息，例如打印 packet 的内容
        // ...

        // 根据情况决定是否要退出程序或进行其他错误处理

        av_packet_unref(&cleaned_packet);
        return VIDEO_ERROR_IO_FAILED;
    }

    // 更新统计信息
    update_statistics(ctx, packet);

    return VIDEO_SUCCESS;
}

VideoResult stream_net_publisher_write_trailer(StreamNetPublisherContext *ctx)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (ctx->state != PUBLISHER_STATE_CONNECTED)
    {
        return VIDEO_SUCCESS; // 如果未连接，不需要写尾部
    }

    if (ctx->format_ctx && ctx->header_written)
    {
        int ret = av_write_trailer(ctx->format_ctx);
        if (ret < 0)
        {
            // video_log(LOG_LEVEL_ERROR, "Error writing stream trailer, error: %d", ret);
            // 不返回错误，因为这是清理操作
        }
        else
        {
            // video_log(LOG_LEVEL_INFO, "Stream trailer written");
        }

        ctx->header_written = 0;
    }

    return VIDEO_SUCCESS;
}

// 批量写入
VideoResult stream_net_publisher_write_packets(StreamNetPublisherContext *ctx, AVPacket **packets, int packet_count)
{
    if (!ctx || !packets)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    VideoResult result = VIDEO_SUCCESS;

    for (int i = 0; i < packet_count; i++)
    {
        if (packets[i])
        {
            VideoResult packet_result = stream_net_publisher_write_packet(ctx, packets[i]);
            if (packet_result != VIDEO_SUCCESS)
            {
                result = packet_result;
                // 继续处理剩余包，但记录错误
            }
        }
    }

    return result;
}

// 状态信息
int64_t stream_net_publisher_get_bytes_sent(const StreamNetPublisherContext *ctx);
int64_t stream_net_publisher_get_packets_sent(const StreamNetPublisherContext *ctx);
VideoResult stream_net_publisher_get_stats(const StreamNetPublisherContext *ctx, PublisherStats *stats);
const char *stream_net_publisher_get_state_string(PublisherState state);

// 回调设置
// void stream_net_publisher_set_error_callback(StreamNetPublisherContext* ctx, ErrorCallback callback, void* user_data);
// void stream_net_publisher_set_status_callback(StreamNetPublisherContext* ctx, StatusCallback callback, void* user_data);

// 配置获取
const StreamPublisherConfig *stream_net_publisher_get_config(const StreamNetPublisherContext *ctx);

static void update_statistics(StreamNetPublisherContext *ctx, AVPacket *packet)
{
    if (!ctx || !packet)
        return;

    ctx->stats.bytes_sent += packet->size;
    ctx->stats.packets_sent++;
    ctx->stats.last_packet_time = get_current_time_ms();
}

static int64_t get_current_time_ms(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

// 设置输入缓冲区
VideoResult stream_set_input_buffer(StreamNetPublisherContext *ctx, PipelineBuffer *input)
{
    if (!ctx)
    {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    ctx->input_buffer = input;
    return VIDEO_SUCCESS;
}
