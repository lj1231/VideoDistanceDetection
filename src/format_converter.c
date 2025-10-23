// format_converter.c
#include "format_converter.h"
#include <libswscale/swscale.h>

struct FormatConverter {
    struct SwsContext* sws_ctx;
    int src_width;
    int src_height;
    int src_format;
    int dst_width;
    int dst_height;
    int dst_format;
};

FormatConverter* format_converter_create(int src_width, int src_height, int src_format,
                                        int dst_width, int dst_height, int dst_format) {
    if (src_width <= 0 || src_height <= 0 || dst_width <= 0 || dst_height <= 0) {
        video_log(LOG_LEVEL_ERROR, "Invalid dimensions: %dx%d -> %dx%d", 
                 src_width, src_height, dst_width, dst_height);
        return NULL;
    }
    
    FormatConverter* converter = (FormatConverter*)calloc(1, sizeof(FormatConverter));
    if (!converter) {
        video_log(LOG_LEVEL_ERROR, "Failed to allocate converter");
        return NULL;
    }
    
    converter->src_width = src_width;
    converter->src_height = src_height;
    converter->src_format = src_format;
    converter->dst_width = dst_width;
    converter->dst_height = dst_height;
    converter->dst_format = dst_format;
    
    // 创建转换上下文
    converter->sws_ctx = sws_getContext(
        src_width, src_height, src_format,
        dst_width, dst_height, dst_format,
        SWS_BILINEAR, NULL, NULL, NULL);
    
    if (!converter->sws_ctx) {
        video_log(LOG_LEVEL_ERROR, "Failed to create SwsContext for %dx%d(%d) -> %dx%d(%d)",
                 src_width, src_height, src_format,
                 dst_width, dst_height, dst_format);
        free(converter);
        return NULL;
    }
    
    video_log(LOG_LEVEL_INFO, "Format converter created: %dx%d(%d) -> %dx%d(%d)",
             src_width, src_height, src_format,
             dst_width, dst_height, dst_format);
    
    return converter;
}

VideoResult format_converter_convert(FormatConverter* converter, 
                                   AVFrame* src_frame, AVFrame** dst_frame) {
    if (!converter || !src_frame || !dst_frame) {
        return VIDEO_ERROR_INVALID_PARAM;
    }
    
    // 验证输入帧格式
    if (src_frame->width != converter->src_width || 
        src_frame->height != converter->src_height ||
        src_frame->format != converter->src_format) {
        
        video_log(LOG_LEVEL_ERROR, "Frame format mismatch: expected %dx%d(%d), got %dx%d(%d)",
                 converter->src_width, converter->src_height, converter->src_format,
                 src_frame->width, src_frame->height, src_frame->format);
        return VIDEO_ERROR_INVALID_PARAM;
    }
    
    // 分配目标帧
    AVFrame* output_frame = av_frame_alloc();
    if (!output_frame) {
        video_log(LOG_LEVEL_ERROR, "Failed to allocate output frame");
        return VIDEO_ERROR_ALLOC_FAILED;
    }
    
    output_frame->format = converter->dst_format;
    output_frame->width = converter->dst_width;
    output_frame->height = converter->dst_height;
    output_frame->pts = src_frame->pts;
    output_frame->pkt_dts = src_frame->pkt_dts;
    
    // 分配帧缓冲区
    int ret = av_frame_get_buffer(output_frame, 0);
    if (ret < 0) {
        video_log(LOG_LEVEL_ERROR, "Failed to allocate frame buffer: %d", ret);
        av_frame_free(&output_frame);
        return VIDEO_ERROR_ALLOC_FAILED;
    }
    
    // 执行格式转换
    ret = sws_scale(converter->sws_ctx,
                   (const uint8_t* const*)src_frame->data, src_frame->linesize,
                   0, src_frame->height,
                   output_frame->data, output_frame->linesize);
    
    if (ret <= 0) {
        video_log(LOG_LEVEL_ERROR, "Format conversion failed: %d", ret);
        av_frame_free(&output_frame);
        return VIDEO_ERROR_ENCODE_FAILED;
    }
    
    *dst_frame = output_frame;
    return VIDEO_SUCCESS;
}

void format_converter_destroy(FormatConverter* converter) {
    if (converter) {
        if (converter->sws_ctx) {
            sws_freeContext(converter->sws_ctx);
        }
        free(converter);
    }
}

int format_converter_get_dst_width(FormatConverter* converter) {
    return converter ? converter->dst_width : 0;
}

int format_converter_get_dst_height(FormatConverter* converter) {
    return converter ? converter->dst_height : 0;
}

int format_converter_get_dst_format(FormatConverter* converter) {
    return converter ? converter->dst_format : AV_PIX_FMT_NONE;
}