#include "image_process.h"
#include <opencv2/opencv.hpp>

#ifdef __cplusplus
extern "C" {
#endif

int h264_frame_to_mat(ImageFrame* frame, cv::Mat& out_mat) {
    // 入参校验
    if (!frame || !frame->data || frame->size == 0 || frame->width <= 0 || frame->height <= 0) {
        std::cerr << "无效的 H.264 帧数据" << std::endl;
        return -1;
    }

    // 初始化 H.264 解码器
    const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    AVCodecContext* codec_ctx = avcodec_alloc_context3(codec);
    if (!codec || !codec_ctx) {
        std::cerr << "H.264 解码器初始化失败" << std::endl;
        avcodec_free_context(&codec_ctx);
        return -2;
    }

    // 配置解码器参数
    codec_ctx->width = frame->width;
    codec_ctx->height = frame->height;
    codec_ctx->pix_fmt = AV_PIX_FMT_YUV420P;  // H.264 解码默认输出 YUV420P
    codec_ctx->codec_id = AV_CODEC_ID_H264;

    // 打开解码器
    if (avcodec_open2(codec_ctx, codec, nullptr) < 0) {
        std::cerr << "打开 H.264 解码器失败" << std::endl;
        avcodec_free_context(&codec_ctx);
        return -3;
    }

    // 封装 H.264 数据为 AVPacket
    AVPacket* pkt = av_packet_alloc();
    pkt->data = frame->data;
    pkt->size = frame->size;

    // 解码得到 YUV 帧
    AVFrame* yuv_frame = av_frame_alloc();
    int ret = avcodec_send_packet(codec_ctx, pkt);
    if (ret < 0 || avcodec_receive_frame(codec_ctx, yuv_frame) < 0) {
        std::cerr << "H.264 帧解码失败" << std::endl;
        av_frame_free(&yuv_frame);
        av_packet_free(&pkt);
        avcodec_free_context(&codec_ctx);
        return -4;
    }

    // 初始化格式转换器（YUV420P → BGR24）
    SwsContext* sws_ctx = sws_getContext(
        yuv_frame->width, yuv_frame->height, AV_PIX_FMT_YUV420P,  // 源格式
        yuv_frame->width, yuv_frame->height, AV_PIX_FMT_BGR24,    // 目标格式（OpenCV 兼容）
        SWS_BILINEAR, nullptr, nullptr, nullptr                   // 插值算法
    );
    if (!sws_ctx) {
        std::cerr << "初始化格式转换器失败" << std::endl;
        av_frame_free(&yuv_frame);
        av_packet_free(&pkt);
        avcodec_free_context(&codec_ctx);
        return -5;
    }

    // 分配 BGR 帧内存并转换
    AVFrame* bgr_frame = av_frame_alloc();
    bgr_frame->width = yuv_frame->width;
    bgr_frame->height = yuv_frame->height;
    bgr_frame->format = AV_PIX_FMT_BGR24;
    if (av_frame_get_buffer(bgr_frame, 32) < 0) {  // 32 字节对齐
        std::cerr << "分配 BGR 帧缓冲区失败" << std::endl;
        sws_freeContext(sws_ctx);
        av_frame_free(&bgr_frame);
        av_frame_free(&yuv_frame);
        av_packet_free(&pkt);
        avcodec_free_context(&codec_ctx);
        return -6;
    }

    // 执行格式转换（YUV → BGR）
    sws_scale(
        sws_ctx,
        yuv_frame->data, yuv_frame->linesize,  // 源数据及行间距
        0, yuv_frame->height,                  // 源数据高度
        bgr_frame->data, bgr_frame->linesize   // 目标数据及行间距
    );

    // 转换为 cv::Mat（直接映射内存，不复制数据）
    out_mat = cv::Mat(
                  bgr_frame->height, bgr_frame->width,
                  CV_8UC3,                // 8位无符号整数，3通道（BGR）
                  bgr_frame->data[0],     // 数据首地址
                  bgr_frame->linesize[0]  // 行间距（步长）
                  )
                  .clone();  // 克隆一份数据，避免后续内存释放导致失效

    // 释放所有资源
    sws_freeContext(sws_ctx);
    av_frame_free(&bgr_frame);
    av_frame_free(&yuv_frame);
    av_packet_free(&pkt);
    avcodec_free_context(&codec_ctx);

    if (out_mat.empty()) {
        std::cerr << "转换为 cv::Mat 失败" << std::endl;
        return -7;
    }

    return 0;
}

// int mat_to_avframe(const cv::Mat& mat, AVFrame** frame) {
//     // 入参校验
//     if (mat.empty() || mat.type() != CV_8UC3) {
//         std::cerr << "无效的 cv::Mat（必须是非空 3 通道 BGR 格式）" << std::endl;
//         return -1;
//     }

//     // 1. 初始化 AVFrame（若未分配）
//     if (!*frame) {
//         *frame = av_frame_alloc();
//         if (!*frame) {
//             std::cerr << "AVFrame 分配失败" << std::endl;
//             return -2;
//         }
//     }

//     // 2. 设置 AVFrame 基本参数
//     (*frame)->width = mat.cols;
//     (*frame)->height = mat.rows;
//     (*frame)->format = AV_PIX_FMT_YUV420P;  // 目标格式：YUV420P（编码常用）

//     // 3. 为 AVFrame 分配数据缓冲区（仅首次调用时）
//     if ((*frame)->data[0] == nullptr) {
//         int ret = av_frame_get_buffer(*frame, 32);  // 32 字节对齐
//         if (ret < 0) {
//             std::cerr << "AVFrame 缓冲区分配失败（错误码：" << ret << "）" << std::endl;
//             av_frame_free(frame);
//             return -3;
//         }
//     }

//     // 4. BGR 转 YUV420P（使用 sws_scale 进行格式转换）
//     SwsContext* sws_ctx = sws_getContext(
//         mat.cols, mat.rows, AV_PIX_FMT_BGR24,    // 源格式：BGR24（cv::Mat 格式）
//         mat.cols, mat.rows, AV_PIX_FMT_YUV420P,  // 目标格式：YUV420P
//         SWS_BILINEAR, nullptr, nullptr, nullptr  // 插值算法：双线性（平衡速度和质量）
//     );
//     if (!sws_ctx) {
//         std::cerr << "格式转换器（sws_ctx）初始化失败" << std::endl;
//         av_frame_free(frame);
//         return -4;
//     }

//     // 5. 执行转换（将 BGR 数据写入 AVFrame 的 YUV 缓冲区）
//     const uint8_t* src_data[1] = {mat.data};  // BGR 数据首地址
//     int src_linesize[1] = {mat.step};         // BGR 行间距（cv::Mat 的 step）
//     sws_scale(
//         sws_ctx,
//         src_data, src_linesize, 0, mat.rows,  // 源数据
//         (*frame)->data, (*frame)->linesize    // 目标数据（AVFrame 的 YUV 缓冲区）
//     );

//     // 6. 释放格式转换器
//     sws_freeContext(sws_ctx);

//     return 0;
// }

int mat_to_avframe(const cv::Mat& mat, AVFrame** frame) {
    // 1. 输入参数校验
    // if (mat.empty() || mat.cols != 2592 || mat.rows != 1944) {
    //     std::cerr << "[ERROR] 输入 Mat 必须是 2592×1944 尺寸！" << std::endl;
    //     return -1;
    // }

    if (mat.empty() ) {
        std::cerr << "[ERROR] 输入 Mat 必须是 2592×1944 尺寸！" << std::endl;
        return -1;
    }
    if (!frame) {
        std::cerr << "[ERROR] AVFrame** 指针不能为空！" << std::endl;
        return -1;
    }

    // 2. 计算降采样尺寸（固定高度720，保持宽高比）
    const int target_height = 600;
    double scale = static_cast<double>(target_height) / mat.rows; // 缩放比例
    int target_width = static_cast<int>(mat.cols * scale);       // 目标宽度：960
    cv::Size target_size(target_width, target_height);

    // 3. 降采样：2592×1944 → 960×720（INTER_AREA 适合降采样，画质损失最小）
    cv::Mat dst_mat;
    resize(mat, dst_mat, target_size, 0, 0, cv::INTER_AREA);

    // 4. 初始化 AVFrame（函数内分配内存，调用方后续释放）
    *frame = av_frame_alloc();
    if (!*frame) {
        std::cerr << "[ERROR] AVFrame 分配失败！" << std::endl;
        return -1;
    }

    // 5. 配置 AVFrame 参数
    (*frame)->width = target_width;
    (*frame)->height = target_height;
    (*frame)->format = AV_PIX_FMT_YUV420P; // YUV420P 格式
    (*frame)->pts = AV_NOPTS_VALUE;         // 初始化为无时间戳，推流时设置

    // 6. 分配 AVFrame 缓冲区（存储 YUV 数据）
    int ret = av_frame_get_buffer(*frame, 0);
    if (ret < 0) {
        char errbuf[1024];
        av_strerror(ret, errbuf, sizeof(errbuf));
        std::cerr << "[ERROR] AVFrame 缓冲区分配失败：" << errbuf << std::endl;
        av_frame_free(frame); // 分配失败，释放已分配的 AVFrame
        return -1;
    }

    // 7. 初始化缩放上下文（BGR → YUV420P，格式转换核心）
    SwsContext* sws_ctx = sws_getContext(
        dst_mat.cols, dst_mat.rows, AV_PIX_FMT_BGR24,  // 输入：BGR 格式（OpenCV 默认）
        target_width, target_height, AV_PIX_FMT_YUV420P,// 输出：YUV420P 格式
        SWS_BILINEAR, NULL, NULL, NULL                  // 插值方法：平衡速度和画质
    );
    if (!sws_ctx) {
        std::cerr << "[ERROR] 缩放上下文（sws_ctx）初始化失败！" << std::endl;
        av_frame_free(frame);
        return -1;
    }

    // 8. 格式转换 + 数据填充到 AVFrame
    const uint8_t* src_data[1] = {dst_mat.data};          // OpenCV Mat 数据指针（BGR）
    const int src_linesize[1] = {dst_mat.cols * 3};       // BGR 每行字节数（width × 3 通道）
    sws_scale(
        sws_ctx,
        src_data, src_linesize, 0, dst_mat.rows,    // 输入数据：降采样后的 BGR 图像
        (*frame)->data, (*frame)->linesize           // 输出数据：填充到 AVFrame（YUV420P）
    );

    // 9. 释放临时资源（缩放上下文）
    sws_freeContext(sws_ctx);

    // std::cout << "[INFO] Mat → AVFrame 转换成功：" 
    //           << mat.cols << "×" << mat.rows << " → " 
    //           << target_width << "×" << target_height << "（YUV420P）" << std::endl;
    // imwrite("dst_image.jpg", dst_mat);
    return 0;
}

// 图像处理函数
void process_image_frame(VideoProcessContext* ctx, ImageFrame* frame) {
    // 1. 将原始 MJPG 数据复制到 std::vector（确保数据持久有效）
    std::vector<unsigned char> mjpg_data(frame->data, frame->data + frame->size);

    // 2. 用 vector 的数据创建 Mat（此时数据由 vector 管理，不会被意外释放）
    cv::Mat jpg_mat(1, mjpg_data.size(), CV_8UC1, mjpg_data.data());

    // 3. 解码（使用 IMREAD_UNCHANGED 提高兼容性）
    cv::Mat img = cv::imdecode(jpg_mat, cv::IMREAD_UNCHANGED);

    // 4. 检查解码结果
    if (img.empty()) {
        std::cerr << "解码失败！数据大小：" << mjpg_data.size() << "字节" << std::endl;
    } else {
        // std::cout << "解码成功，图像尺寸：" << img.cols << "×" << img.rows << std::endl;
    }

    // 5. 图像处理流程

    // 6. 转换为 AVFrame
    int ret = mat_to_avframe(img, &frame->avframe);
    // int ret = mat_2592x1944_to_avframe_720p(img, frame->avframe);
    if (ret != 0) {
        std::cerr << "转换失败（错误码：" << ret << "）" << std::endl;
    }

    // static int frame_count = 0;
    // AVRational timebase = {1, 90000};
    // int fps = 5;
    // frame->avframe->pts = frame->frame_number * timebase.den / fps;
    // frame->avframe->pkt_dts = frame->avframe->pts;
    // printf("CONVERTED - PTS: %lld, DTS: %lld\n", frame->avframe->pts, frame->avframe->pkt_dts);
    
}

#ifdef __cplusplus
}
#endif 
