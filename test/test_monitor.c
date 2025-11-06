// main.c
#include <signal.h>
#include <unistd.h>
#include "format_converter.h"
#include "stream_publisher.h"
#include "video_capture.h"
#include "video_common.h"
#include "video_encoder.h"
#include "video_monitor.h"

static int g_running = 1;

// signal handler
void signal_handler(int sig) {
    g_running = 0;
    printf("\nReceived signal %d, shutting down...\n", sig);
}

int main(int argc, char** argv) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    int ret;
    ret = video_global_init();
    if (ret != VIDEO_SUCCESS) {
        printf("Global initialization failed: %d\n", ret);
        return 1;
    }

    video_set_log_level(LOG_LEVEL_INFO);

    // create module
    VideoMonitorContext* monitor = video_monitor_create();

    // config module
    VideoMonitorConfig monitor_config = video_monitor_config_default();
    VideoCaptureConfig capture_config = video_capture_config_default();

    // init module
    video_monitor_init(monitor, &monitor_config, &capture_config);

    // open module
    video_monitor_open(monitor);
    g_running = 1;

    while (g_running) {
        sleep(1);
    }

    // close module
    video_monitor_close(monitor);

    // destory module
    video_monitor_destroy(monitor);

    return 0;
}