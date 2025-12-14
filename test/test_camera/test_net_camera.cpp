// test_camera.cpp

#include <stdio.h>
#include <time.h>  // 用于生成时间戳文件名
#include <unistd.h>
#include <iostream>
#include <string>
#include <vector>

#include <20160906/inc/common/IPCNetSDK.h>
// #include <20160906/inc/inf_cgi_include/NET_CGI.h>
// #include <20160906/inc/inf_search_include/SearchDevice.h>
#include "curl.h"
#include "libxml/parser.h"
#include "libxml/xmlmemory.h"

#include "pipeline_common.h"
#include "video_net_capture.h"

int main() {
    VideoResult ret;

    PipelineBuffer* buf_capture_to_process = create_buffer(10);

    if (!buf_capture_to_process) {
        fprintf(stderr, "Failed to create buffers\n");
        return -1;
    }

    VideoNetCaptureContext* capture = video_net_capture_create();
    printf("1ok!\n");

    VideoCaptureConfig capture_config = video_capture_config_default();
    printf("2ok!\n");

    int result = video_net_capture_init(capture, &capture_config);
    printf("result:%d!\n", result);

    // capture
    ret = video_net_capture_open(capture);
    printf("ret:%d!\n", ret);


    sleep(5);

    video_net_capture_destory(capture);

    return 0;
}