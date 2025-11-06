#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define PORT 8080
#define BUFFER_SIZE 1024
#define CHANGE_INTERVAL 8  // 参数变化间隔（秒）

// 模拟相机参数
typedef struct {
    int exposure;
    int gain;
    int resolution[2];
    int auto_focus;  // 0: 关闭, 1: 开启
    int white_balance;
} CameraParams;

typedef struct
{
    int width;
    int height;
    int frame_rate;
    int pixel_format;
} VideoCaptureConfig;

// 全局参数（加锁保护并发访问）
// CameraParams global_params = {100, 5, {1920, 1080}, 1, 4500};
VideoCaptureConfig global_params = {1280, 720, 30, 1};
time_t last_change_time;
pthread_mutex_t params_mutex = PTHREAD_MUTEX_INITIALIZER;

// 定时更新参数的线程函数
void* update_params_thread(void* arg) {
    while (1) {
        sleep(CHANGE_INTERVAL);
        pthread_mutex_lock(&params_mutex);

        // 模拟参数变化
        global_params.pixel_format = global_params.pixel_format + 1;

        printf("[参数更新] width=%d, height=%d, frame_rate=%d, pixel_format=%d\n",
               global_params.width,
               global_params.height,
               global_params.frame_rate,
               global_params.pixel_format);

        pthread_mutex_unlock(&params_mutex);
    }
    return NULL;
}

// 解析URL中的device_id
void parse_device_id(const char* buffer, char* device_id) {
    const char* query_start = strstr(buffer, "device_id=");
    if (query_start) {
        query_start += 10;  // 跳过 "device_id="
        const char* end = strstr(query_start, " HTTP/");
        if (end) {
            strncpy(device_id, query_start, end - query_start);
            device_id[end - query_start] = '\0';
        }
    } else {
        strcpy(device_id, "unknown");
    }
}

// 处理客户端请求
void handle_client(int client_socket) {
    char buffer[BUFFER_SIZE] = {0};
    ssize_t bytes_read = read(client_socket, buffer, BUFFER_SIZE - 1);
    if (bytes_read < 0) {
        perror("read failed");
        close(client_socket);
        return;
    }

    // 检查是否是参数查询接口
    if (strstr(buffer, "GET /api/camera/params") == NULL) {
        // 非目标接口返回404
        const char* response =
            "HTTP/1.1 404 Not Found\r\n"
            "Content-Type: application/json\r\n"
            "Connection: close\r\n\r\n"
            "{\"error\": \"Endpoint not found\"}";
        send(client_socket, response, strlen(response), 0);
        close(client_socket);
        return;
    }

    // 解析设备ID
    char device_id[64] = {0};
    parse_device_id(buffer, device_id);

    // 生成JSON响应
    pthread_mutex_lock(&params_mutex);
    char json_response[512];
    snprintf(json_response, sizeof(json_response),
             "{"
             "\"device_id\": \"%s\","
             "\"params\": {"
             "\"width\": %d,"
             "\"height\": %d,"
             "\"frame_rate\": %d,"
             "\"pixel_format\": %d"
             "},"
             "\"timestamp\": %ld"
             "}",
             device_id,
             global_params.width,
             global_params.height,
             global_params.frame_rate,
             global_params.pixel_format,
             (long)time(NULL));
    pthread_mutex_unlock(&params_mutex);

    // 构建HTTP响应
    char response[1024];
    snprintf(response, sizeof(response),
             "HTTP/1.1 200 OK\r\n"
             "Content-Type: application/json\r\n"
             "Content-Length: %zu\r\n"
             "Connection: close\r\n\r\n"
             "%s",
             strlen(json_response),
             json_response);

    // 发送响应
    send(client_socket, response, strlen(response), 0);
    printf("[处理请求] device_id=%s, 响应: %s\n", device_id, json_response);

    close(client_socket);
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    pthread_t update_thread;

    // 初始化参数更新时间
    last_change_time = time(NULL);

    // 创建参数更新线程
    if (pthread_create(&update_thread, NULL, update_params_thread, NULL) != 0) {
        perror("pthread_create failed");
        return 1;
    }

    // 创建TCP套接字
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // 设置地址重用
    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;  // 监听所有本地地址
    address.sin_port = htons(PORT);

    // 绑定端口
    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }

    // 监听连接（最大等待队列10）
    if (listen(server_fd, 10) < 0) {
        perror("listen failed");
        exit(EXIT_FAILURE);
    }

    printf("C语言相机参数服务器启动，端口: %d\n", PORT);
    printf("测试接口: http://localhost:%d/api/camera/params?device_id=test_camera\n", PORT);
    printf("参数每%d秒自动变化一次\n", CHANGE_INTERVAL);

    // 循环处理客户端连接
    while (1) {
        if ((new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen)) < 0) {
            perror("accept failed");
            continue;
        }

        // 处理当前客户端请求（单线程，简单处理）
        handle_client(new_socket);
    }

    // 清理（实际不会执行，需手动中断）
    close(server_fd);
    pthread_mutex_destroy(&params_mutex);
    return 0;
}