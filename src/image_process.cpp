#include "image_process.h"
#include "CircleDetector.h"
#include <opencv2/opencv.hpp>

#ifdef __cplusplus
extern "C" {
#endif


int circle_detect(cv::Mat origin_image, cv::Mat &result_image, std::vector<DetectedMarker> &result_markers) {

    // 1. 设置相机内参
    cv::Mat K = (cv::Mat_<double>(3, 3) <<
                5871.07902890569, 0, 635.8235694057429,
                0, 4402.929269579973, 354.9513307107072,
                0, 0, 1);

    // 2. 配置检测参数
    DetectorParams params;
    params.min_axis_length = 25.0;          // 最小轴长5像素
    params.max_axis_length = 100.0;        // 最大轴长500像素
    params.min_axis_ratio = 0.6;           // 最小轴比0.3
    params.fit_error_thresh = 2.0;         // 拟合误差阈值2像素
    params.min_contour_points = 20;        // 最小轮廓点数
    params.marker_radius = 0.025;          // 标志点实际半径25mm
    params.check_coding_dot = false;       // 不检查编码点特征
    params.canny_low_thresh = 30.0;
    params.canny_high_thresh = 150.0;

    // 3. 创建检测器
    CircleMarkerDetector detector(K, params);
    cv::Mat image = origin_image.clone();
    if (image.empty()) {
        std::cerr << "无法读取图像: " << std::endl;
        return -1;
    }

    // 检测并估计位姿
    // std::vector<DetectedMarker> markers = detector.detectAndEstimatePose(image);
    result_markers = detector.detectAndEstimatePose(image);

    // 输出结果
    // std::cout << "\n检测到 " << markers.size() << " 个标志点:\n" << std::endl;

    // 绘制并显示结果
    // cv::Mat result = detector.drawResults(image, markers, true);
    result_image = detector.drawResults(image, result_markers, true);

    // cv::namedWindow("Detection Result", cv::WINDOW_NORMAL);
    // cv::imshow("Detection Result", result);

    // 保存结果
    std::string output_img = "detection_result.png";
    std::string output_txt = "detection_result.txt";
    // cv::imwrite(output_img, result);
    // detector.saveResults(markers, output_txt, true);

    // std::cout << "结果已保存: " << output_img << ", " << output_txt << std::endl;

    // cv::waitKey(0);

    return 0;
}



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


int h264_frame_to_mat_ctx(VideoProcessContext* ctx, ImageFrame* frame, cv::Mat& out_mat) {
    // 入参校验
    if (!frame || !frame->data || frame->size == 0 || frame->width <= 0 || frame->height <= 0) {
        std::cerr << "无效的 H.264 帧数据" << std::endl;
        return -1;
    }

    // 初始化 H.264 解码器
    const AVCodec* codec = ctx->codec;
    AVCodecContext* codec_ctx = ctx->codec_ctx;

    // 封装 H.264 数据为 AVPacket
    AVPacket* pkt = av_packet_alloc();
    // AVPacket* pkt = ctx->pkt;
    pkt->data = frame->data;
    pkt->size = frame->size;

    // 解码得到 YUV 
    // AVFrame* yuv_frame = ctx->yuv_frame;
    AVFrame* yuv_frame = av_frame_alloc();
    int ret = avcodec_send_packet(codec_ctx, pkt);
    if (ret < 0 || avcodec_receive_frame(codec_ctx, yuv_frame) < 0) {
        std::cerr << "H.264 帧解码失败" << std::endl;
        // av_frame_free(&yuv_frame);
        // av_packet_free(&pkt);
        // avcodec_free_context(&codec_ctx);
        return -4;
    }

    SwsContext* sws_ctx = ctx->sws_ctx;

    // 分配 BGR 帧内存并转换
    // AVFrame* bgr_frame = ctx->bgr_frame;
    AVFrame* bgr_frame = av_frame_alloc();
    bgr_frame->width = yuv_frame->width;
    bgr_frame->height = yuv_frame->height;
    bgr_frame->format = AV_PIX_FMT_BGR24;
    if (av_frame_get_buffer(bgr_frame, 32) < 0) {  // 32 字节对齐
        std::cerr << "分配 BGR 帧缓冲区失败" << std::endl;
        // sws_freeContext(sws_ctx);
        // av_frame_free(&bgr_frame);
        // av_frame_free(&yuv_frame);
        // av_packet_free(&pkt);
        // avcodec_free_context(&codec_ctx);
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
    // sws_freeContext(sws_ctx);
    av_frame_free(&bgr_frame);
    av_frame_free(&yuv_frame);
    av_packet_free(&pkt);

    if (out_mat.empty()) {
        std::cerr << "转换为 cv::Mat 失败" << std::endl;
        return -7;
    }

    return 0;
}


int mat_to_avframe(const cv::Mat& mat, AVFrame** frame) {
    
    // 1. 输入参数校验
    if (mat.empty() ) {
        std::cerr << "[ERROR] 输入 Mat 必须是 2592×1944 尺寸！" << std::endl;
        return -1;
    }
    if (!frame) {
        std::cerr << "[ERROR] AVFrame** 指针不能为空！" << std::endl;
        return -1;
    }

    // 2. 计算降采样尺寸
    const int target_height = 720;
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
    (*frame)->format = AV_PIX_FMT_YUV420P; 
    (*frame)->pts = AV_NOPTS_VALUE;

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

    return 0;
}

int mat_to_avframe_ctx(const cv::Mat& mat, AVFrame** frame) {
    // 1. 核心输入参数校验（删除冗余的尺寸校验）
    if (mat.empty() || mat.type() != CV_8UC3) { // 仅校验非空+3通道BGR（OpenCV默认）
        std::cerr << "[ERROR] 输入 Mat 必须是非空的8位3通道BGR图像！" << std::endl;
        return -1;
    }
    if (!frame || *frame) { // 防止传入非空的AVFrame**，避免内存泄漏
        std::cerr << "[ERROR] AVFrame** 指针不能为空，且必须指向NULL！" << std::endl;
        return -1;
    }

    // 2. 计算降采样尺寸（保持原逻辑：按高度720等比例缩放，目标960×720）
    const int target_height = 720;
    double scale = static_cast<double>(target_height) / mat.rows;
    int target_width = static_cast<int>(mat.cols * scale);
    cv::Size target_size(target_width, target_height);
    std::cout << "[INFO] 图像降采样：" << mat.cols << "×" << mat.rows 
         << " → " << target_width << "×" << target_height << std::endl;

    // 3. 降采样：INTER_AREA适合降采样，画质损失最小（保持原逻辑）
    cv::Mat dst_mat;
    resize(mat, dst_mat, target_size, 0, 0, cv::INTER_AREA);

    // 4. 初始化AVFrame（调用方后续释放，保持原逻辑）
    *frame = av_frame_alloc();
    if (!*frame) {
        std::cerr << "[ERROR] AVFrame 内存分配失败！" << std::endl;
        return -1;
    }

    // 5. 配置AVFrame核心参数（YUV420P，保持原逻辑）
    (*frame)->width = target_width;
    (*frame)->height = target_height;
    (*frame)->format = AV_PIX_FMT_YUV420P;
    (*frame)->pts = AV_NOPTS_VALUE; // 时间戳由调用方赋值

    // 6. 分配AVFrame缓冲区（对齐数设为32，适配瑞芯微RK板卡，避免内存对齐错误）
    int ret = av_frame_get_buffer(*frame, 32); // 0→32，RKMPP硬编/硬解推荐32/64对齐
    if (ret < 0) {
        char errbuf[1024];
        av_strerror(ret, errbuf, sizeof(errbuf));
        std::cerr << "[ERROR] AVFrame 缓冲区分配失败：" << errbuf << std::endl;
        av_frame_free(frame);
        return -1;
    }

    // 【修复问题2】标记AVFrame为可写状态，确保sws_scale能正常写入YUV数据
    ret = av_frame_make_writable(*frame);
    if (ret < 0) {
        char errbuf[1024];
        av_strerror(ret, errbuf, sizeof(errbuf));
        std::cerr << "[ERROR] 标记AVFrame可写失败：" << errbuf << std::endl;
        av_frame_free(frame);
        return -1;
    }

    // 7. 初始化SWS缩放上下文（BGR24→YUV420P，保持原逻辑）
    SwsContext* sws_ctx = sws_getContext(
        dst_mat.cols, dst_mat.rows, AV_PIX_FMT_BGR24,  // 输入：降采样后的BGR
        target_width, target_height, AV_PIX_FMT_YUV420P,// 输出：YUV420P
        SWS_BILINEAR, NULL, NULL, NULL                  // 平衡速度和画质
    );
    if (!sws_ctx) {
        std::cerr << "[ERROR] SWS格式转换上下文初始化失败！" << std::endl;
        av_frame_free(frame);
        return -1;
    }

    // 【修复问题1】SWS输入指针按规范定义（打包格式BGR24的标准传参方式）
    // 关键：定义为const uint8_t *const[] 二维数组，符合sws_scale的入参规范
    const uint8_t* const src_data[] = {dst_mat.data};
    const int src_linesize[] = {static_cast<int>(dst_mat.step)}; // 用Mat.step代替cols*3，适配非连续Mat

    // 8. 格式转换：BGR24 → YUV420P，填充到AVFrame（保持原逻辑，入参已修复）
    sws_scale(
        sws_ctx,
        src_data, src_linesize, 0, dst_mat.rows,    // 输入：BGR数据
        (*frame)->data, (*frame)->linesize           // 输出：YUV数据写入AVFrame
    );

    // 9. 释放临时资源（SWS上下文，保持原逻辑）
    sws_freeContext(sws_ctx);

    std::cout << "[INFO] Mat→AVFrame转换成功！格式：BGR24→YUV420P，尺寸：" 
         << target_width << "×" << target_height << std::endl;

    return 0;
}

int process_image_frame_distance(VideoProcessContext* ctx, 
                                ImageFrame* frame, 
                                double *x, 
                                double *y, 
                                double *z,
                                int *count) 
{
    cv::Mat img;
    int ret = h264_frame_to_mat_ctx(ctx, frame, img);
    if(ret < 0)
    {
        return -1;
    }

    // 4. 检查解码结果
    if (img.empty()) {
        std::cerr << "解码失败！数据大小：" << std::endl;
    } else {
        std::cout << "解码成功，图像尺寸：" << img.cols << "×" << img.rows << std::endl;
    }

    // 5. 图像处理流程
    cv::Mat result_image;
    std::vector<DetectedMarker> result_markers;
    circle_detect(img, result_image, result_markers);
    *count = result_markers.size();
    std::cout << "--- 标志点 count: " << *count << " ---" << std::endl;

    int i=0;

    // for (const auto& marker : result_markers) {
    //     //二维信息
    //     std::cout << "--- 标志点 ID: " << marker.id << " ---" << std::endl;
    //     std::cout << "  椭圆中心: (" << marker.center.x << ", " << marker.center.y << ")" << std::endl;
    //     std::cout << "  长轴/短轴: " << marker.major_axis << " / " << marker.minor_axis << " 像素" << std::endl;
    //     std::cout << "  轴比: " << marker.axis_ratio << std::endl;
    //     std::cout << "  拟合误差: " << marker.fit_error << " 像素" << std::endl;

    //     //三维信息
    //     if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size()) {
    //         const CirclePose& pose = marker.poses[marker.best_pose_idx];
    //         std::cout << "  3D位置: [" << pose.position.transpose() << "] m" << std::endl;//单解

    //         x[i]=pose.position(0);
    //         y[i]=pose.position(1);
    //         z[i]=pose.position(2);
    //         i++;

    //         std::cout << "  法向量: [" << pose.normal.transpose() << "]" << std::endl;
    //         std::cout << "  重投影误差: " << pose.reprojection_error << std::endl;

    //         // 输出所有解
    //         std::cout << "  共 " << marker.poses.size() << " 个位姿解:" << std::endl;
    //         for (size_t i = 0; i < marker.poses.size(); ++i) {
    //             const auto& p = marker.poses[i];
    //             std::cout << "    解" << i + 1 << ": pos=[" << p.position.transpose()
    //                 << "], err=" << p.reprojection_error;
    //             if ((int)i == marker.best_pose_idx) std::cout << " [最佳]";
    //             std::cout << std::endl;
    //         }
    //     }
    //     std::cout << std::endl;
    // }

    // cv::imwrite("./result_image.jpg",result_image);

    // 6. 转换为 AVFrame
    ret = mat_to_avframe(result_image, &frame->avframe);
    if (ret != 0) {
        std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
        return -1;
    }

    return 0;
    
}

static void write_file(const char* name, const void* ptr, int len) {
    FILE* fp = fopen(name, "wb+");
    if (fp) {
        fwrite(ptr, len, 1, fp);
        fclose(fp);
    } else {
        sprintf((char*)stderr, "create file %s failed!!!\n", name);
    }
}

cv::Mat jpeg_to_mat(unsigned char* jpeg_data, size_t jpeg_size)
{
    // 把JPEG字节存进一个Mat
    cv::Mat buf(1, jpeg_size, CV_8UC1, jpeg_data);
    // 解码成图像Mat
    cv::Mat img = cv::imdecode(buf, cv::IMREAD_COLOR);  // 解码成BGR格式
    return img;
}


void process_image_frame_uni(VideoProcessContext* ctx, ImageFrame* frame, double* distance)
{
    static int cnt = 0;
    // char name[100];
    // snprintf(name, sizeof(name), "_%d.jpg", cnt++);
    std::string image_path = std::to_string(cnt)+".jpg";
    cnt++;

    cv::Mat img = jpeg_to_mat(frame->data, frame->size);
    // cv::imshow("JPEG Frame", frame_img);
    // cv::imwrite(image_path, frame_img);  // 保存成文件


    // 5. 图像处理流程
    *distance = 10;
    cv::Mat result_image;
    std::vector<DetectedMarker> result_markers;
    circle_detect(img, result_image, result_markers);

    for (const auto& marker : result_markers) {
        //二维信息
        std::cout << "--- 标志点 ID: " << marker.id << " ---" << std::endl;
        std::cout << "  椭圆中心: (" << marker.center.x << ", " << marker.center.y << ")" << std::endl;
        std::cout << "  长轴/短轴: " << marker.major_axis << " / " << marker.minor_axis << " 像素" << std::endl;
        std::cout << "  轴比: " << marker.axis_ratio << std::endl;
        std::cout << "  拟合误差: " << marker.fit_error << " 像素" << std::endl;

        //三维信息
        if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size()) {
            const CirclePose& pose = marker.poses[marker.best_pose_idx];
            std::cout << "  3D位置: [" << pose.position.transpose() << "] m" << std::endl;//单解
            std::cout << "  法向量: [" << pose.normal.transpose() << "]" << std::endl;
            std::cout << "  重投影误差: " << pose.reprojection_error << std::endl;

            // 输出所有解
            std::cout << "  共 " << marker.poses.size() << " 个位姿解:" << std::endl;
            for (size_t i = 0; i < marker.poses.size(); ++i) {
                const auto& p = marker.poses[i];
                std::cout << "    解" << i + 1 << ": pos=[" << p.position.transpose()
                    << "], err=" << p.reprojection_error;
                if ((int)i == marker.best_pose_idx) std::cout << " [最佳]";
                std::cout << std::endl;
            }
        }
        std::cout << std::endl;
    }

    // 6. 转换为 AVFrame
    int ret = mat_to_avframe(result_image, &frame->avframe);
    // int ret = mat_to_avframe(img, &frame->avframe);
    if (ret != 0) {
        std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
    }

}

#ifdef __cplusplus
}
#endif 
