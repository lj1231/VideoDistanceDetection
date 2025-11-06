// video_monitor.c
#include "video_monitor.h"

#include "cjson/cJSON.h"

// HTTP响应数据结构
typedef struct {
    char* data;
    size_t size;
} HttpResponse;

// 相机参数监控上下文
struct VideoMonitorContext {
    pthread_t monitor_thread;
    int is_open;

    VideoMonitorConfig config;
    VideoCaptureConfig current_video_config;
    VideoCaptureConfig server_video_config;

    // 回调函数
    ParameterChangeCallback on_parameter_change;

    // 统计信息
    int failed_queries;
    int consecutive_errors;
    int total_queries;
    int config_changes;
};

static int query_server_config(VideoMonitorContext* monitor);
static int compare_camera_params(const VideoCaptureConfig* p1, const VideoCaptureConfig* p2);
static void* monitor_thread_func(void* arg);


VideoMonitorContext* video_monitor_create(void) {
    VideoMonitorContext* monitor = (VideoMonitorContext*)malloc(sizeof(VideoMonitorContext));
    if (!monitor) {
        return NULL;
    }

    memset(monitor, 0, sizeof(VideoMonitorContext));
    curl_global_init(CURL_GLOBAL_DEFAULT);

    return monitor;
}

void video_monitor_destroy(VideoMonitorContext* monitor) {
    if (!monitor) {
        return;
    }

    video_monitor_close(monitor);
    curl_global_cleanup();

    free(monitor);
}

// 参数变更回调函数
void on_parameter_change_callback(VideoMonitorContext* monitor) {
    VideoCaptureConfig* current = &monitor->current_video_config;
    VideoCaptureConfig* server = &monitor->server_video_config;

    if (current->frame_rate != server->frame_rate) {
        // 相机通讯函数

        video_log(LOG_LEVEL_INFO, "Camera frame rate changed.");
    } else if (current->width != server->width || current->height != server->height) {
        // 相机通讯函数

        video_log(LOG_LEVEL_INFO, "Camera width&height changed.");
    } else if (current->pixel_format != server->pixel_format) {
        // 相机通讯函数

        video_log(LOG_LEVEL_INFO, "Camera pixel_format changed.");
    }
}

VideoResult video_monitor_init(VideoMonitorContext* monitor, const VideoMonitorConfig* monitor_config, const VideoCaptureConfig* video_config) {
    if (!monitor || !monitor_config || !video_config) {
        return -1;
    }

    memcpy(&monitor->config, monitor_config, sizeof(VideoMonitorConfig));
    memcpy(&monitor->current_video_config, video_config, sizeof(VideoCaptureConfig));
    memcpy(&monitor->server_video_config, video_config, sizeof(VideoCaptureConfig));

    monitor->is_open = 0;
    monitor->on_parameter_change = on_parameter_change_callback;

    return VIDEO_SUCCESS;
}

// 从流信息解析相机参数数据
static VideoResult parse_server_response(char* data, VideoCaptureConfig* config) {
    if (!data || !config) {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    // 1. 解析JSON字符串为cJSON对象
    cJSON* root = cJSON_Parse(data);
    if (!root) {
        fprintf(stderr, "解析失败：JSON格式错误（%s）\n", cJSON_GetErrorPtr());
        return -1;
    }

    // 2. 提取"params"对象（JSON中的核心参数在params字段下）
    cJSON* params = cJSON_GetObjectItem(root, "params");
    if (!params || !cJSON_IsObject(params)) {
        fprintf(stderr, "解析失败：未找到有效的params字段\n");
        cJSON_Delete(root);  // 释放JSON对象
        return -1;
    }

    // 3. 逐个提取参数并检查有效性
    cJSON* width = cJSON_GetObjectItem(params, "width");
    cJSON* height = cJSON_GetObjectItem(params, "height");
    cJSON* frame_rate = cJSON_GetObjectItem(params, "frame_rate");
    cJSON* pixel_format = cJSON_GetObjectItem(params, "pixel_format");

    // 检查参数是否存在且为数字类型
    if (!width || !cJSON_IsNumber(width) ||
        !height || !cJSON_IsNumber(height) ||
        !frame_rate || !cJSON_IsNumber(frame_rate) ||
        !pixel_format || !cJSON_IsNumber(pixel_format)) {
        fprintf(stderr, "解析失败：参数缺失或类型错误\n");
        cJSON_Delete(root);
        return -1;
    }

    // 4. 填充结构体（将JSON数字转换为int）
    config->width = width->valueint;
    config->height = height->valueint;
    config->frame_rate = frame_rate->valueint;
    config->pixel_format = pixel_format->valueint;

    // 5. 释放cJSON资源（避免内存泄漏）
    cJSON_Delete(root);

    return VIDEO_SUCCESS;
}

// HTTP回写函数
static size_t write_callback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t realsize = size * nmemb;
    HttpResponse* response = (HttpResponse*)userp;

    char* ptr = realloc(response->data, response->size + realsize + 1);
    if (!ptr)
        return 0;

    response->data = ptr;
    memcpy(&(response->data[response->size]), contents, realsize);
    response->size += realsize;
    response->data[response->size] = 0;

    return realsize;
}

// 查询服务器相机参数
static int query_server_config(VideoMonitorContext* monitor) {
    CURL* curl;
    CURLcode res;
    char url[512];

    curl = curl_easy_init();
    if (!curl) {
        monitor->failed_queries++;
        monitor->consecutive_errors++;
        return -1;
    }

    // 构建查询URL
    snprintf(url, sizeof(url), "%s/api/camera/params?device_id=%s",
             monitor->config.server_url, monitor->config.device_id);
    // printf("构建的查询URL: %s\n", url);  // 关键：打印URL检查

    HttpResponse response = {0};

    // 设置CURL选项
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, monitor->config.timeout_sec);

    res = curl_easy_perform(curl);
    monitor->total_queries++;

    if (res != CURLE_OK) {
        fprintf(stderr, "Server query failed: %s\n", curl_easy_strerror(res));
        monitor->failed_queries++;
        monitor->consecutive_errors++;

        // if (monitor->on_status_change && monitor->consecutive_errors > 3) {
        //     monitor->on_status_change("connection_error", res, monitor->callback_user_data);
        // }

        if (response.data)
            free(response.data);
        curl_easy_cleanup(curl);
        return -1;
    }

    // // 重置连续错误计数
    // if (monitor->consecutive_errors > 0) {
    //     monitor->consecutive_errors = 0;
    //     if (monitor->on_status_change) {
    //         monitor->on_status_change("connection_restored", 0, monitor->callback_user_data);
    //     }
    // }

    // 解析服务器响应
    if (response.data && response.size > 0) {
        VideoCaptureConfig server_video_config;
        if (parse_server_response(response.data, &monitor->server_video_config) == 0) {
            printf("Succeed to parse server response\n");
            // printf("宽度: %d, 高度: %d, 帧率: %d, 像素格式: %d\n",
            //        server_video_config.width,
            //        server_video_config.height,
            //        server_video_config.frame_rate,
            //        server_video_config.pixel_format);
        } else {
            printf("Failed to parse server response\n");
        }

    } else {
        printf("Empty response from server\n");
    }

    if (response.data) {
        free(response.data);
    }

    curl_easy_cleanup(curl);
    return 0;
}

// 比较参数是否变化
static int compare_camera_params(const VideoCaptureConfig* p1, const VideoCaptureConfig* p2) {
    return (p1->width != p2->width ||
            p1->height != p2->height ||
            p1->frame_rate != p2->frame_rate ||
            p1->pixel_format != p2->pixel_format);
}

// 监控线程函数
static void* monitor_thread_func(void* arg) {
    VideoMonitorContext* monitor = (VideoMonitorContext*)arg;

    while (monitor->is_open) {
        // 1. 查询服务器相机参数，写入server_video_config
        query_server_config(monitor);

        // 2. 判断参数变化，比较server_video_config和current_video_config
        if (compare_camera_params(&monitor->current_video_config, &monitor->server_video_config)) {
            // 触发本地回调函数
            if (monitor->on_parameter_change) {
                monitor->on_parameter_change(monitor);
            }
            monitor->config_changes++;

            // 更新current_video_config
            monitor->current_video_config = monitor->server_video_config;
        }

        // 3. 等待下一次轮询
        int sleep_count = 0;
        while (sleep_count < monitor->config.poll_interval && monitor->is_open) {
            sleep(1);
            sleep_count++;
        }
    }

    return NULL;
}

VideoResult video_monitor_open(VideoMonitorContext* monitor) {
    if (!monitor)
        return VIDEO_ERROR_INVALID_PARAM;

    if (monitor->is_open) {
        printf("Enhanced monitor is already running\n");
        return VIDEO_SUCCESS;
    }

    // 创建监控线程
    if (pthread_create(&monitor->monitor_thread, NULL, monitor_thread_func, monitor) != 0) {
        video_log(LOG_LEVEL_ERROR, "Failed to create monitor thread");
        monitor->is_open = 0;
        return -1;
    }
    monitor->is_open = 1;

    return 0;
}

VideoResult video_monitor_close(VideoMonitorContext* monitor) {
    if (!monitor) {
        return VIDEO_ERROR_INVALID_PARAM;
    }

    if (!monitor->is_open) {
        return VIDEO_SUCCESS;
    }

    monitor->is_open = 0;
    if (pthread_join(monitor->monitor_thread, NULL) != 0) {
        video_log(LOG_LEVEL_ERROR, "等待线程退出失败");
        return VIDEO_ERROR_IO_FAILED;
    }

    video_log(LOG_LEVEL_INFO, "Successfully close monitor");
    return VIDEO_SUCCESS;
}

VideoCaptureConfig* video_monitor_get_current_params(VideoMonitorContext* monitor) {
    if(!monitor)
    {
        return NULL;
    }

    return &monitor->current_video_config;
}

VideoMonitorConfig video_monitor_config_default(void) {
    VideoMonitorConfig config = {0};

    strcpy(config.server_url, "http://localhost:8080");
    strcpy(config.device_id, "test");
    strcpy(config.api_key, "abc123xyz");

    config.poll_interval = 3;
    config.timeout_sec = 3;

    return config;
}