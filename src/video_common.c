// video_common.c
#include "video_common.h"

// static LogLevel g_log_level = LOG_LEVEL_INFO;

// 全局初始化
VideoResult video_global_init(void)
{
    static int initialized = 0;

    if (!initialized)
    {
        // av_register_all();
        // avformat_network_init();
        // avdevice_register_all();
        initialized = 1;
        // video_log(LOG_LEVEL_INFO, "FFmpeg global initialization completed");
    }

    return VIDEO_SUCCESS;
}

// // 日志函数
// void video_set_log_level(LogLevel level)
// {
//     g_log_level = level;
//     av_log_set_level(level == LOG_LEVEL_DEBUG ? AV_LOG_DEBUG : level == LOG_LEVEL_INFO ? AV_LOG_INFO
//                                                            : level == LOG_LEVEL_WARN   ? AV_LOG_WARNING
//                                                                                        : AV_LOG_ERROR);
// }

// void video_log(LogLevel level, const char *format, ...)
// {
//     if (level > g_log_level)
//     {
//         return;
//     }

//     const char *level_str = "DEBUG";
//     if (level == LOG_LEVEL_ERROR)
//         level_str = "ERROR";
//     else if (level == LOG_LEVEL_WARN)
//         level_str = "WARN";
//     else if (level == LOG_LEVEL_INFO)
//         level_str = "INFO";

//     va_list args;
//     va_start(args, format);

//     fprintf(level == LOG_LEVEL_ERROR ? stderr : stdout, "[%s] ", level_str);
//     vfprintf(level == LOG_LEVEL_ERROR ? stderr : stdout, format, args);
//     fprintf(level == LOG_LEVEL_ERROR ? stderr : stdout, "\n");

//     va_end(args);
// }

// int avframe_to_png(AVFrame *frame, const char *output_path)
// {
//     if (!frame || !output_path) {
//         fprintf(stderr, "无效的输入参数\n");
//         return -1;
//     }

//     // 1. 查找PNG编码器
//     const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_PNG);
//     if (!codec) {
//         fprintf(stderr, "找不到PNG编码器（可能需要安装libpng）\n");
//         return -1;
//     }

//     // 2. 创建编码器上下文
//     AVCodecContext *c = avcodec_alloc_context3(codec);
//     if (!c) {
//         fprintf(stderr, "无法分配编码器上下文\n");
//         return -1;
//     }

//     // 3. 配置编码器参数（PNG常用RGB24格式）
//     c->width = frame->width;
//     c->height = frame->height;
//     c->time_base = (AVRational){1, 1}; // PNG为单帧，时间基无关紧要
//     c->pix_fmt = AV_PIX_FMT_RGB24;     // PNG推荐使用RGB24格式
//     // PNG无需设置比特率，由压缩算法自动处理

//     // 4. 打开编码器
//     if (avcodec_open2(c, codec, NULL) < 0) {
//         fprintf(stderr, "无法打开PNG编码器\n");
//         avcodec_free_context(&c);
//         return -1;
//     }

//     // 5. 转换输入帧的像素格式（转为RGB24）
//     AVFrame *rgb_frame = av_frame_alloc();
//     if (!rgb_frame) {
//         fprintf(stderr, "无法分配RGB帧\n");
//         goto cleanup;
//     }
//     rgb_frame->format = AV_PIX_FMT_RGB24;
//     rgb_frame->width = frame->width;
//     rgb_frame->height = frame->height;
//     if (av_frame_get_buffer(rgb_frame, 0) < 0) {
//         fprintf(stderr, "无法分配RGB帧缓冲区\n");
//         goto cleanup;
//     }

//     // 初始化像素格式转换器（YUV->RGB）
//     struct SwsContext *sws_ctx = sws_getContext(
//         frame->width, frame->height, frame->format,
//         rgb_frame->width, rgb_frame->height, AV_PIX_FMT_RGB24,
//         SWS_BILINEAR, NULL, NULL, NULL
//     );
//     if (!sws_ctx) {
//         fprintf(stderr, "无法初始化像素格式转换器\n");
//         goto cleanup;
//     }

//     // 执行格式转换
//     sws_scale(
//         sws_ctx, frame->data, frame->linesize, 0, frame->height,
//         rgb_frame->data, rgb_frame->linesize
//     );

//     // 6. 编码RGB帧为PNG
//     AVPacket *pkt = av_packet_alloc();
//     if (!pkt) {
//         fprintf(stderr, "无法分配数据包\n");
//         goto cleanup;
//     }

//     // 发送帧到编码器
//     if (avcodec_send_frame(c, rgb_frame) < 0) {
//         fprintf(stderr, "发送帧到编码器失败\n");
//         goto cleanup;
//     }

//     // 接收编码后的PNG数据包
//     int ret = avcodec_receive_packet(c, pkt);
//     if (ret < 0) {
//         fprintf(stderr, "接收PNG数据包失败: %d\n", ret);
//         goto cleanup;
//     }

//     // 7. 写入PNG文件
//     FILE *f = fopen(output_path, "wb");
//     if (!f) {
//         fprintf(stderr, "无法打开输出文件: %s\n", output_path);
//         goto cleanup;
//     }
//     fwrite(pkt->data, 1, pkt->size, f);
//     fclose(f);
//     printf("PNG保存成功: %s\n", output_path);

// cleanup:
//     // 释放所有资源
//     av_packet_free(&pkt);
//     sws_freeContext(sws_ctx);
//     av_frame_free(&rgb_frame);
//     avcodec_close(c);
//     avcodec_free_context(&c);
//     return 0;
// }

// int avframe_to_jpg(AVFrame *frame, const char *output_path) {
//     if (!frame || !output_path) {
//         fprintf(stderr, "无效的输入参数\n");
//         return -1;
//     }

//     // 1. 查找JPEG编码器
//     const AVCodec *codec = avcodec_find_encoder(AV_CODEC_ID_MJPEG);
//     if (!codec) {
//         fprintf(stderr, "找不到MJPEG编码器\n");
//         return -1;
//     }

//     // 2. 创建编码器上下文
//     AVCodecContext *c = avcodec_alloc_context3(codec);
//     if (!c) {
//         fprintf(stderr, "无法分配编码器上下文\n");
//         return -1;
//     }

//     // 3. 配置编码器参数
//     c->width = frame->width;       // 图像宽度（需与输入帧一致）
//     c->height = frame->height;     // 图像高度（需与输入帧一致）
//     c->time_base = (AVRational){1, 25}; // 时间基（无关紧要，JPG为单帧）
//     c->framerate = (AVRational){25, 1}; // 帧率（无关紧要）
//     c->pix_fmt = AV_PIX_FMT_YUV420P;    // JPEG通常使用YUV420P格式
//     c->bit_rate = 400000;          // 比特率（影响画质，可调整）

//     // 4. 打开编码器
//     if (avcodec_open2(c, codec, NULL) < 0) {
//         fprintf(stderr, "无法打开编码器\n");
//         avcodec_free_context(&c);
//         return -1;
//     }

//     // 5. 转换输入帧的像素格式（如果不是YUV420P）
//     AVFrame *yuv_frame = NULL;
//     struct SwsContext *sws_ctx = NULL;
//     if (frame->format != AV_PIX_FMT_YUV420P) {
//         // 分配YUV420P格式的帧
//         yuv_frame = av_frame_alloc();
//         yuv_frame->format = AV_PIX_FMT_YUV420P;
//         yuv_frame->width = frame->width;
//         yuv_frame->height = frame->height;
//         if (av_frame_get_buffer(yuv_frame, 0) < 0) {
//             fprintf(stderr, "无法分配YUV帧缓冲区\n");
//             goto cleanup;
//         }

//         // 初始化像素格式转换器
//         sws_ctx = sws_getContext(
//             frame->width, frame->height, frame->format,
//             yuv_frame->width, yuv_frame->height, AV_PIX_FMT_YUV420P,
//             SWS_BILINEAR, NULL, NULL, NULL
//         );
//         if (!sws_ctx) {
//             fprintf(stderr, "无法初始化像素格式转换器\n");
//             goto cleanup;
//         }

//         // 执行转换
//         sws_scale(
//             sws_ctx, frame->data, frame->linesize, 0, frame->height,
//             yuv_frame->data, yuv_frame->linesize
//         );
//     } else {
//         // 输入帧已为YUV420P，直接使用
//         yuv_frame = frame;
//     }

//     // 6. 编码帧为JPG
//     AVPacket *pkt = av_packet_alloc();
//     if (!pkt) {
//         fprintf(stderr, "无法分配数据包\n");
//         goto cleanup;
//     }

//     // 发送帧到编码器
//     if (avcodec_send_frame(c, yuv_frame) < 0) {
//         fprintf(stderr, "发送帧到编码器失败\n");
//         goto cleanup;
//     }

//     // 接收编码后的数据包
//     if (avcodec_receive_packet(c, pkt) < 0) {
//         fprintf(stderr, "接收编码数据包失败\n");
//         goto cleanup;
//     }

//     // 7. 写入JPG文件
//     FILE *f = fopen(output_path, "wb");
//     if (!f) {
//         fprintf(stderr, "无法打开输出文件: %s\n", output_path);
//         goto cleanup;
//     }
//     fwrite(pkt->data, 1, pkt->size, f);
//     fclose(f);
//     printf("JPG保存成功: %s\n", output_path);

// cleanup:
//     // 释放资源
//     av_packet_free(&pkt);
//     if (sws_ctx) sws_freeContext(sws_ctx);
//     if (frame->format != AV_PIX_FMT_YUV420P) av_frame_free(&yuv_frame); // 仅释放转换后的帧
//     avcodec_close(c);
//     avcodec_free_context(&c);
//     return 0;
// }
