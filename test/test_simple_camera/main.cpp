#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
// OpenCV C语言头文件
#include <opencv2/opencv.h>
// FFmpeg C语言头文件
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>


#include <signal.h>
#include <unistd.h>
#include "format_converter.h"
#include "stream_publisher.h"
// #include "video_capture.h"
#include "video_common.h"
// #include "video_encoder.h"

#include "pipeline_common.h"
#include "video_net_capture.h"
#include "video_net_encoder.h"
#include "video_net_process.h"


// 推流配置参数
#define RTMP_URL "rtmp://122.51.125.235:1935/live/stream123"
#define VIDEO_WIDTH 640     // 推流图像宽度
#define VIDEO_HEIGHT 480    // 推流图像高度
#define FPS 25              // 帧率
#define BITRATE 800000      // 码率（800kbps）
#define GOP_SIZE 50         // GOP大小（每50帧一个I帧）

// 错误处理宏
#define CHECK_ERROR(ret, msg) \
    if (ret < 0) { \
        char err_buf[1024]; \
        av_strerror(ret, err_buf, sizeof(err_buf)); \
        fprintf(stderr, "%s failed: %s (ret=%d)\n", msg, err_buf, ret); \
        goto cleanup; \
    }

int main(int argc, char *argv[]) {

    av_log_set_level(AV_LOG_DEBUG);

    PipelineBuffer* buf_capture_to_process = create_buffer(10);
    PipelineBuffer* buf_process_to_encode = create_buffer(10);
    PipelineBuffer* buf_encode_to_stream = create_buffer(10);

    if (!buf_capture_to_process || !buf_process_to_encode || !buf_encode_to_stream) {
        fprintf(stderr, "Failed to create buffers\n");
        return -1;
    }

    VideoNetCaptureContext* capture = video_net_capture_create();
    VideoProcessContext* process = video_process_create(1);
    // VideoNetEncoderContext* encoder = video_net_encoder_create(1);


    VideoCaptureConfig capture_config = video_net_capture_config_default();
    // VideoEncoderConfig encoder_config = video_encoder_config_default();

    video_net_capture_init(capture, &capture_config);
    // video_net_encoder_init(encoder,&encoder_config);

    // capture
    capture_set_output_buffer(capture, buf_capture_to_process);
    video_process_set_buffers(process, buf_capture_to_process, buf_process_to_encode);
    // video_net_encoder_set_buffers(encoder,buf_process_to_encode,buf_encode_to_stream);




    // -------------------------- 1. 初始化FFmpeg上下文 --------------------------
    AVFormatContext *fmt_ctx = NULL;
    AVOutputFormat *out_fmt = NULL;
    AVStream *video_stream = NULL;
    const AVCodec *video_codec = NULL;
    AVCodecContext *codec_ctx = NULL;
    SwsContext *sws_ctx = NULL;
    AVPacket *pkt = NULL;
    AVFrame *frame = NULL;
    int ret = 0;

    // 注册FFmpeg组件（兼容旧版本）
    av_register_all();
    avformat_network_init();

    // 分配输出格式上下文（FLV封装，RTMP推流）
    ret = avformat_alloc_output_context2(&fmt_ctx, NULL, "flv", RTMP_URL);
    CHECK_ERROR(ret, "avformat_alloc_output_context2");
    out_fmt = fmt_ctx->oformat;

    // -------------------------- 2. 创建视频流并配置编码器 --------------------------
    // 查找H.264编码器（libx264）
    video_codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!video_codec) {
        fprintf(stderr, "Failed to find H.264 encoder\n");
        goto cleanup;
    }

    // 创建视频流
    video_stream = avformat_new_stream(fmt_ctx, video_codec);
    if (!video_stream) {
        fprintf(stderr, "Failed to create video stream\n");
        goto cleanup;
    }
    video_stream->id = fmt_ctx->nb_streams - 1;

    // 分配编码器上下文
    codec_ctx = avcodec_alloc_context3(video_codec);
    if (!codec_ctx) {
        fprintf(stderr, "Failed to alloc codec context\n");
        goto cleanup;
    }

    // 配置编码器参数
    codec_ctx->codec_id = video_codec->id;
    codec_ctx->codec_type = AVMEDIA_TYPE_VIDEO;
    codec_ctx->width = VIDEO_WIDTH;
    codec_ctx->height = VIDEO_HEIGHT;
    codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;  // H.264强制YUV420P
    codec_ctx->bit_rate = BITRATE;
    codec_ctx->gop_size = GOP_SIZE;
    codec_ctx->framerate = av_make_q(FPS, 1);  // 帧率
    codec_ctx->time_base = av_make_q(1, FPS);  // 时间基
    codec_ctx->max_b_frames = 0;              // 关闭B帧，降低延迟
    codec_ctx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;  // FLV需要全局头

    // 设置x264编码器参数（低延迟、快速编码）
    AVDictionary *codec_opts = NULL;
    av_dict_set(&codec_opts, "preset", "ultrafast", 0);
    av_dict_set(&codec_opts, "tune", "zerolatency", 0);
    av_dict_set(&codec_opts, "profile", "baseline", 0);

    // 打开编码器
    ret = avcodec_open2(codec_ctx, video_codec, &codec_opts);
    av_dict_free(&codec_opts);  // 释放字典
    CHECK_ERROR(ret, "avcodec_open2");

    // 复制编码器参数到视频流
    ret = avcodec_parameters_from_context(video_stream->codecpar, codec_ctx);
    CHECK_ERROR(ret, "avcodec_parameters_from_context");
    video_stream->time_base = codec_ctx->time_base;

    // 打印推流信息
    av_dump_format(fmt_ctx, 0, RTMP_URL, 1);

    // -------------------------- 3. 打开RTMP输出流并写入头 --------------------------
    if (!(out_fmt->flags & AVFMT_NOFILE)) {
        ret = avio_open(&fmt_ctx->pb, RTMP_URL, AVIO_FLAG_WRITE);
        CHECK_ERROR(ret, "avio_open");
    }

    // 写入RTMP流头
    ret = avformat_write_header(fmt_ctx, NULL);
    CHECK_ERROR(ret, "avformat_write_header");

    // -------------------------- 4. 初始化图像转换和编码缓冲区 --------------------------
    // 初始化SwsContext：OpenCV的BGR24转FFmpeg的YUV420P
    sws_ctx = sws_getContext(
        VIDEO_WIDTH, VIDEO_HEIGHT, AV_PIX_FMT_BGR24,  // 输入格式：BGR24（OpenCV Mat）
        VIDEO_WIDTH, VIDEO_HEIGHT, AV_PIX_FMT_YUV420P, // 输出格式：YUV420P
        SWS_BICUBIC, NULL, NULL, NULL                 // 插值算法
    );
    if (!sws_ctx) {
        fprintf(stderr, "Failed to create SwsContext\n");
        goto cleanup;
    }

    // 分配AVFrame（存储YUV数据）
    frame = av_frame_alloc();
    if (!frame) {
        fprintf(stderr, "Failed to alloc AVFrame\n");
        goto cleanup;
    }
    frame->format = codec_ctx->pix_fmt;
    frame->width = codec_ctx->width;
    frame->height = codec_ctx->height;
    ret = av_frame_get_buffer(frame, 32);  // 分配帧缓冲区
    CHECK_ERROR(ret, "av_frame_get_buffer");

    // 分配AVPacket（存储编码后的H.264数据）
    pkt = av_packet_alloc();
    if (!pkt) {
        fprintf(stderr, "Failed to alloc AVPacket\n");
        goto cleanup;
    }

    // -------------------------- 5. OpenCV C接口读取图像（摄像头/视频） --------------------------
    // CvCapture *capture = NULL;
    // // 选项1：从摄像头读取（设备0）
    // // capture = cvCreateCameraCapture(0);
    // // 选项2：从本地视频读取（替换为你的视频路径）
    // capture = cvCreateFileCapture("test_video.mp4");
    // if (!capture) {
    //     fprintf(stderr, "Failed to open camera/video\n");
    //     goto cleanup;
    // }

    // // 设置摄像头/视频的分辨率（可选）
    // cvSetCaptureProperty(capture, CV_CAP_PROP_FRAME_WIDTH, VIDEO_WIDTH);
    // cvSetCaptureProperty(capture, CV_CAP_PROP_FRAME_HEIGHT, VIDEO_HEIGHT);
    // cvSetCaptureProperty(capture, CV_CAP_PROP_FPS, FPS);


    video_net_capture_open(capture);
    video_process_open(process);

    // IplImage *ipl_img = NULL;  // OpenCV C接口的图像结构
    int64_t start_time = av_gettime();  // 推流开始时间
    int frame_index = 0;                // 帧索引
    int is_open = 1;

    fprintf(stdout, "Start pushing stream to %s\n", RTMP_URL);

    // 循环读取帧并推流
    while (is_open) {


        ImageFrame frame;

        // 从输入缓冲区获取帧
        if (buffer_pop(ctx->input_buffer, &frame) == 0)
        {
            // 编码图像帧
            encode_image_frame(ctx, &frame);
        }else{
            usleep(1000);
        }



        // 调整图像尺寸（确保与推流分辨率一致）
        // IplImage *resized_img = cvCreateImage(cvSize(VIDEO_WIDTH, VIDEO_HEIGHT), ipl_img->depth, ipl_img->nChannels);
        // cvResize(ipl_img, resized_img, CV_INTER_LINEAR);

        // // -------------------------- 5.1 BGR24转YUV420P --------------------------
        // ret = av_frame_make_writable(frame);
        // CHECK_ERROR(ret, "av_frame_make_writable");

        // // 构造输入图像数据指针（BGR24格式）
        // const uint8_t *in_data[1] = {resized_img->imageData};
        // int in_linesize[1] = {resized_img->widthStep};

        // // 格式转换：BGR24 -> YUV420P
        // sws_scale(
        //     sws_ctx, in_data, in_linesize, 0, VIDEO_HEIGHT,
        //     frame->data, frame->linesize
        // );

        // -------------------------- 5.2 设置帧时间戳 --------------------------
        frame->pts = frame_index;
        frame_index++;

        // -------------------------- 5.3 编码YUV数据为H.264 --------------------------
        ret = avcodec_send_frame(codec_ctx, frame);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            cvReleaseImage(&resized_img);
            continue;
        }
        CHECK_ERROR(ret, "avcodec_send_frame");

        // 读取编码后的数据包
        while (ret >= 0) {
            ret = avcodec_receive_packet(codec_ctx, pkt);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            CHECK_ERROR(ret, "avcodec_receive_packet");

            // ---------------------- 5.4 调整时间戳并推流 ----------------------
            av_packet_rescale_ts(pkt, codec_ctx->time_base, video_stream->time_base);
            pkt->stream_index = video_stream->index;

            // 写入RTMP流
            ret = av_interleaved_write_frame(fmt_ctx, pkt);
            if (ret == AVERROR(EAGAIN)) {
                av_packet_unref(pkt);
                continue;
            }
            CHECK_ERROR(ret, "av_interleaved_write_frame");
            av_packet_unref(pkt);  // 释放数据包引用
        }

        // -------------------------- 5.5 控制推流帧率 --------------------------
        int64_t now = av_gettime();
        int64_t delay = (frame_index * 1000000 / FPS) - (now - start_time);
        if (delay > 0) {
            av_usleep((unsigned int)delay);
        }

        // 释放调整尺寸后的图像
        cvReleaseImage(&resized_img);
    }

    // -------------------------- 6. 发送编码器尾帧（冲刷编码器） --------------------------
    ret = avcodec_send_frame(codec_ctx, NULL);
    CHECK_ERROR(ret, "avcodec_send_frame (flush)");
    while (ret >= 0) {
        ret = avcodec_receive_packet(codec_ctx, pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        }
        CHECK_ERROR(ret, "avcodec_receive_packet (flush)");

        av_packet_rescale_ts(pkt, codec_ctx->time_base, video_stream->time_base);
        pkt->stream_index = video_stream->index;
        ret = av_interleaved_write_frame(fmt_ctx, pkt);
        CHECK_ERROR(ret, "av_interleaved_write_frame (flush)");
        av_packet_unref(pkt);
    }

    // -------------------------- 7. 释放资源 --------------------------
cleanup:
    // 写入RTMP流尾
    if (fmt_ctx) {
        av_write_trailer(fmt_ctx);
    }

    // 释放FFmpeg资源
    if (pkt) av_packet_free(&pkt);
    if (frame) av_frame_free(&frame);
    if (sws_ctx) sws_freeContext(sws_ctx);
    if (codec_ctx) avcodec_free_context(&codec_ctx);
    if (fmt_ctx && !(out_fmt->flags & AVFMT_NOFILE)) {
        avio_closep(&fmt_ctx->pb);
    }
    if (fmt_ctx) avformat_free_context(&fmt_ctx);

    // 释放OpenCV资源
    if (capture) cvReleaseCapture(&capture);
    if (ipl_img) cvReleaseImage(&ipl_img);

    avformat_network_deinit();
    fprintf(stdout, "Stream stopped, resources released\n");

    return 0;
}