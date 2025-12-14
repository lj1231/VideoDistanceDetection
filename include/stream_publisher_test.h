// stream_publisher.h


#include "video_common.h"
#include "video_config.h"
#include "video_log.h"

// 发布器句柄
typedef struct StreamPublisherContext StreamPublisherContext;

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

// 创建和销毁
int stream_publisher_create(void);


