// stream_publisher.c

#include "stream_publisher_test.h"
#include <sys/time.h>
#include <errno.h>

extern "C"{
    #include <libavformat/avformat.h>
    #include <libavutil/time.h>
    #include <libavcodec/avcodec.h>
    #include <libswscale/swscale.h>
    #include <libavutil/avutil.h>
    #include <libavutil/imgutils.h>
    #include <libavutil/opt.h>
    #include <libavutil/pixfmt.h>
}


// 创建
int stream_publisher_create(void)
{

        AVDictionary *options = NULL;

    char timeout_str[32];
    // snprintf(timeout_str, sizeof(timeout_str), "%d", ctx->config.timeout);
    av_dict_set(&options, "timeout", timeout_str, 0);
    av_dict_set(&options, "rw_timeout", timeout_str, 0);

    return 0;
}
