// stream_net_publisher.h
#ifndef stream_net_PUBLISHER_H
#define stream_net_PUBLISHER_H

#include "video_common.h"
#include "video_config.h"
#include "pipeline_common.h"

// #include "video_log.h"

#ifdef __cplusplus
extern "C"
{
#endif

#include <libavformat/avformat.h>
#include <libavutil/time.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>
#include <libavutil/rational.h>

    // 发布器句柄
    // typedef struct StreamNetPublisherContext StreamNetPublisherContext;

    // 流状态
    typedef enum
    {
        PUBLISHER_STATE_DISCONNECTED = 0,
        PUBLISHER_STATE_CONNECTING = 1,
        PUBLISHER_STATE_CONNECTED = 2,
        PUBLISHER_STATE_ERROR = 3
    } PublisherState;

    // 统计信息
    typedef struct
    {
        int64_t bytes_sent;
        int64_t packets_sent;
        int64_t start_time;
        int64_t last_packet_time;
        float average_bitrate; // kbps
    } PublisherStats;

    struct StreamNetPublisherContext
    {
        AVFormatContext *format_ctx;
        AVStream *video_stream;
        AVCodecParameters *codec_par;

        StreamPublisherConfig config;
        PublisherState state;
        PublisherStats stats;

        // 回调函数
        ErrorCallback error_callback;
        StatusCallback status_callback;
        void *user_data;

        // 内部状态
        int header_written;
        int64_t start_pts;
        int64_t last_pts;
        AVRational input_timebase;

        int video_params_set;

        // 输出缓冲区
        PipelineBuffer *input_buffer;

        // 工作线程
        pthread_t worker_threads[8]; // 最多8个处理线程
        int worker_count;

        int is_opened;
    };

    // 创建和销毁
    StreamNetPublisherContext *stream_net_publisher_create(void);
    VideoResult stream_net_publisher_init(StreamNetPublisherContext *ctx, const StreamPublisherConfig *config);
    void stream_net_publisher_destroy(StreamNetPublisherContext *ctx);

    // 设置视频参数
    VideoResult stream_net_publisher_set_video_params(StreamNetPublisherContext *ctx,
                                                      int width, int height,
                                                      int codec_id, int pixel_format,
                                                      AVRational timebase, int bit_rate);

    // 连接管理
    VideoResult stream_net_publisher_open(StreamNetPublisherContext *ctx);
    VideoResult stream_net_publisher_close(StreamNetPublisherContext *ctx);
    VideoResult stream_net_publisher_connect(StreamNetPublisherContext *ctx);
    VideoResult stream_net_publisher_disconnect(StreamNetPublisherContext *ctx);
    int stream_net_publisher_is_connected(const StreamNetPublisherContext *ctx);
    PublisherState stream_net_publisher_get_state(const StreamNetPublisherContext *ctx);

    // 流操作
    VideoResult stream_net_publisher_write_header(StreamNetPublisherContext *ctx);
    VideoResult stream_net_publisher_write_packet(StreamNetPublisherContext *ctx, AVPacket *packet);
    VideoResult stream_net_publisher_write_packet_new(StreamNetPublisherContext *ctx, AVPacket *packet);
    VideoResult stream_net_publisher_write_trailer(StreamNetPublisherContext *ctx);

    // 批量写入
    VideoResult stream_net_publisher_write_packets(StreamNetPublisherContext *ctx, AVPacket **packets, int packet_count);

    // 状态信息
    int64_t stream_net_publisher_get_bytes_sent(const StreamNetPublisherContext *ctx);
    int64_t stream_net_publisher_get_packets_sent(const StreamNetPublisherContext *ctx);
    VideoResult stream_net_publisher_get_stats(const StreamNetPublisherContext *ctx, PublisherStats *stats);
    const char *stream_net_publisher_get_state_string(PublisherState state);

    // 回调设置
    void stream_net_publisher_set_error_callback(StreamNetPublisherContext *ctx, ErrorCallback callback, void *user_data);
    void stream_net_publisher_set_status_callback(StreamNetPublisherContext *ctx, StatusCallback callback, void *user_data);

    // 配置获取
    const StreamPublisherConfig *stream_net_publisher_get_config(const StreamNetPublisherContext *ctx);

    VideoResult stream_set_input_buffer(StreamNetPublisherContext *ctx, PipelineBuffer *input);

#ifdef __cplusplus
}
#endif

#endif