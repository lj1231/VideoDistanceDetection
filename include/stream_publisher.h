// stream_publisher.h
#ifndef STREAM_PUBLISHER_H
#define STREAM_PUBLISHER_H

#include "video_common.h"
#include "video_config.h"
// #include "video_log.h"


#ifdef __cplusplus
extern "C" {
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
// typedef struct StreamPublisherContext StreamPublisherContext;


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


struct StreamPublisherContext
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
};


// 创建和销毁
StreamPublisherContext *stream_publisher_create(void);
VideoResult stream_publisher_init(StreamPublisherContext *ctx, const StreamPublisherConfig *config);
void stream_publisher_destroy(StreamPublisherContext *ctx);

// 设置视频参数
VideoResult stream_publisher_set_video_params(StreamPublisherContext *ctx,
                                              int width, int height,
                                              int codec_id, int pixel_format,
                                              AVRational timebase, int bit_rate);

// 连接管理
VideoResult stream_publisher_connect(StreamPublisherContext *ctx);
VideoResult stream_publisher_disconnect(StreamPublisherContext *ctx);
int stream_publisher_is_connected(const StreamPublisherContext *ctx);
PublisherState stream_publisher_get_state(const StreamPublisherContext *ctx);

// 流操作
VideoResult stream_publisher_write_header(StreamPublisherContext *ctx);
VideoResult stream_publisher_write_packet(StreamPublisherContext *ctx, AVPacket *packet);
VideoResult stream_publisher_write_packet_new(StreamPublisherContext *ctx, AVPacket *packet);
VideoResult stream_publisher_write_trailer(StreamPublisherContext *ctx);

// 批量写入
VideoResult stream_publisher_write_packets(StreamPublisherContext *ctx, AVPacket **packets, int packet_count);

// 状态信息
int64_t stream_publisher_get_bytes_sent(const StreamPublisherContext *ctx);
int64_t stream_publisher_get_packets_sent(const StreamPublisherContext *ctx);
VideoResult stream_publisher_get_stats(const StreamPublisherContext *ctx, PublisherStats *stats);
const char *stream_publisher_get_state_string(PublisherState state);

// 回调设置
void stream_publisher_set_error_callback(StreamPublisherContext *ctx, ErrorCallback callback, void *user_data);
void stream_publisher_set_status_callback(StreamPublisherContext *ctx, StatusCallback callback, void *user_data);

// 配置获取
const StreamPublisherConfig *stream_publisher_get_config(const StreamPublisherContext *ctx);


#ifdef __cplusplus
}
#endif


#endif