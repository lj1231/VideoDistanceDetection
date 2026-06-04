#include "image_process.h"
#include "CircleDetector.h"
#include <opencv2/opencv.hpp>

#ifdef __cplusplus
extern "C"
{
#endif

int circle_detect(VideoProcessContext *ctx,
                cv::Mat origin_image, 
                cv::Mat &result_image, 
                std::vector<DetectedMarker> &result_markers)
{
    // 1. 设置相机内参
    cv::Mat K = (cv::Mat_<double>(3, 3) << ctx->detect_config.fx, 0, ctx->detect_config.cx,
                    0, ctx->detect_config.fy, ctx->detect_config.cy,
                    0, 0, 1);

    double k1 = ctx->detect_config.k1;
    double k2 = ctx->detect_config.k2;
    double p1 = ctx->detect_config.p1;
    double p2 = ctx->detect_config.p2;
    double k3 = ctx->detect_config.k3;

    // 2. 配置检测参数
    DetectorParams params;
    params.min_axis_length = ctx->detect_config.min_axis_length;   // 最小轴长5像素
    params.max_axis_length = ctx->detect_config.max_axis_length;  // 最大轴长500像素
    params.min_axis_ratio = ctx->detect_config.min_axis_ratio;     // 最小轴比0.3
    params.fit_error_thresh = ctx->detect_config.fit_error_thresh;   // 拟合误差阈值2像素
    params.min_contour_points = ctx->detect_config.min_contour_points;  // 最小轮廓点数
    params.marker_radius = ctx->detect_config.marker_radius;    // 标志点实际半径25mm
    params.check_coding_dot = ctx->detect_config.check_coding_dot; // 不检查编码点特征
    params.canny_low_thresh = ctx->detect_config.canny_low_thresh;
    params.canny_high_thresh = ctx->detect_config.canny_high_thresh;

    // 3. 创建检测器
    CircleMarkerDetector detector(K, params);
    cv::Mat image = origin_image.clone();
    if (image.empty())
    {
        std::cerr << "无法读取图像: " << std::endl;
        return -1;
    }

    // 检测并估计位姿
    result_markers = detector.detectAndEstimatePose(image);

    // 输出结果
    // std::cout << "\n检测到 " << result_markers.size() << " 个标志点:\n"
    //             << std::endl;

    // 绘制并显示结果
    result_image = detector.drawResults(image, result_markers, true);

    // 保存结果
    std::string output_img = "detection_result.png";
    // std::string output_txt = "detection_result.txt";
    // cv::imwrite(output_img, image);
    // detector.saveResults(markers, output_txt, true);

    return 0;
}

int h264_frame_to_mat_ctx(VideoProcessContext *ctx,
                            ImageFrame *frame,
                            cv::Mat &out_mat)
{
    if (!frame || !frame->data || frame->size == 0)
        return -1;

    AVCodecContext *codec_ctx = ctx->codec_ctx;
    int ret = 0;
    int got_picture = 0;

    // 资源分配
    AVPacket *pkt = av_packet_alloc();
    AVFrame *hw_frame = av_frame_alloc(); // 接收硬解出来的帧
    AVFrame *sw_frame = av_frame_alloc(); // 用于硬件数据到普通内存的拷贝
    AVFrame *bgr_frame = av_frame_alloc();

    if (!pkt || !hw_frame || !sw_frame || !bgr_frame)
    {
        ret = -2;
        goto cleanup;
    }

    pkt->data = frame->data;
    pkt->size = frame->size;

    // 1. 发送数据包
    ret = avcodec_send_packet(codec_ctx, pkt);
    if (ret < 0)
    {
        printf("[worker] send_packet 失败");
        ret = -3;
        goto cleanup;
    }

    // 2. 循环接收解码帧
    while (true)
    {
        ret = avcodec_receive_frame(codec_ctx, hw_frame);

        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF)
        {
            // 正常现象：需要喂入更多的包才能出一帧
            ret = 0;
            goto cleanup;
        }
        else if (ret < 0)
        {
            printf("[worker] receive_frame 错误");
            ret = -4;
            goto cleanup;
        }

        // 走到这里说明成功拿到一帧图像！
        AVFrame *target_frame = hw_frame;

        // 3. 处理硬件帧 DRM_PRIME -> NV12
        if (hw_frame->format == AV_PIX_FMT_DRM_PRIME)
        {
            sw_frame->format = AV_PIX_FMT_NV12; // 指定要拷贝成的格式
            ret = av_hwframe_transfer_data(sw_frame, hw_frame, 0);
            if (ret < 0)
            {
                printf("[worker] 硬件内存拉取到CPU失败");
                ret = -5;
                goto cleanup;
            }
            target_frame = sw_frame; // 拷贝成功，后续使用普通内存帧
        }
        else if (hw_frame->format != AV_PIX_FMT_NV12 && hw_frame->format != AV_PIX_FMT_YUV420P)
        {
            printf("[worker] 未知格式: %d", hw_frame->format);
            ret = -6;
            goto cleanup;
        }

        // 4. 准备 BGR 缓冲区
        bgr_frame->width = target_frame->width;
        bgr_frame->height = target_frame->height;
        bgr_frame->format = AV_PIX_FMT_BGR24;
        if (av_frame_get_buffer(bgr_frame, 32) < 0)
        {
            ret = -7;
            goto cleanup;
        }

        // 5. YUV / NV12 转换到 BGR
        ctx->sws_ctx = sws_getCachedContext(
            ctx->sws_ctx,
            target_frame->width, target_frame->height, (AVPixelFormat)target_frame->format,
            target_frame->width, target_frame->height, AV_PIX_FMT_BGR24,
            SWS_BILINEAR, NULL, NULL, NULL);

        sws_scale(
            ctx->sws_ctx,
            target_frame->data, target_frame->linesize,
            0, target_frame->height,
            bgr_frame->data, bgr_frame->linesize);

        // 6. 转换为 OpenCV Mat 并深拷贝
        out_mat = cv::Mat(
                        bgr_frame->height, bgr_frame->width,
                        CV_8UC3,
                        bgr_frame->data[0],
                        bgr_frame->linesize[0])
                        .clone();

        got_picture = 1;
        break;
    }

cleanup:
    // ✅ 统一释放资源，杜绝内存泄漏
    if (pkt)
        av_packet_free(&pkt);
    if (hw_frame)
        av_frame_free(&hw_frame);
    if (sw_frame)
        av_frame_free(&sw_frame);
    if (bgr_frame)
        av_frame_free(&bgr_frame);

    return got_picture == 1 ? 1 : ret;
}

int mat_to_avframe(const cv::Mat &mat, AVFrame **frame)
{

    // 1. 输入参数校验
    if (mat.empty())
    {
        std::cerr << "[ERROR] 输入 Mat 必须是 2592×1944 尺寸！" << std::endl;
        return -1;
    }
    if (!frame)
    {
        std::cerr << "[ERROR] AVFrame** 指针不能为空！" << std::endl;
        return -1;
    }

    // 2. 计算降采样尺寸
    const int target_height = 1080;
    double scale = static_cast<double>(target_height) / mat.rows; // 缩放比例
    int target_width = static_cast<int>(mat.cols * scale);        // 目标宽度：960
    cv::Size target_size(target_width, target_height);

    // 3. 降采样：2592×1944 → 960×720（INTER_AREA 适合降采样，画质损失最小）
    cv::Mat dst_mat;
    resize(mat, dst_mat, target_size, 0, 0, cv::INTER_AREA);

    // 4. 初始化 AVFrame（函数内分配内存，调用方后续释放）
    *frame = av_frame_alloc();
    if (!*frame)
    {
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
    if (ret < 0)
    {
        char errbuf[1024];
        av_strerror(ret, errbuf, sizeof(errbuf));
        std::cerr << "[ERROR] AVFrame 缓冲区分配失败：" << errbuf << std::endl;
        av_frame_free(frame); // 分配失败，释放已分配的 AVFrame
        return -1;
    }

    // 7. 初始化缩放上下文（BGR → YUV420P，格式转换核心）
    SwsContext *sws_ctx = sws_getContext(
        dst_mat.cols, dst_mat.rows, AV_PIX_FMT_BGR24,    // 输入：BGR 格式（OpenCV 默认）
        target_width, target_height, AV_PIX_FMT_YUV420P, // 输出：YUV420P 格式
        SWS_BILINEAR, NULL, NULL, NULL                   // 插值方法：平衡速度和画质
    );
    if (!sws_ctx)
    {
        std::cerr << "[ERROR] 缩放上下文（sws_ctx）初始化失败！" << std::endl;
        av_frame_free(frame);
        return -1;
    }

    // 8. 格式转换 + 数据填充到 AVFrame
    const uint8_t *src_data[1] = {dst_mat.data};    // OpenCV Mat 数据指针（BGR）
    const int src_linesize[1] = {dst_mat.cols * 3}; // BGR 每行字节数（width × 3 通道）
    sws_scale(sws_ctx,
        src_data, src_linesize, 0, dst_mat.rows, // 输入数据：降采样后的 BGR 图像
        (*frame)->data, (*frame)->linesize       // 输出数据：填充到 AVFrame（YUV420P）
    );

    // 9. 释放临时资源（缩放上下文）
    sws_freeContext(sws_ctx);

    return 0;
}


int mat_to_avframe_ctx(VideoProcessContext *ctx,
                        const cv::Mat &mat, 
                        AVFrame **frame)
{
    // 1. 输入参数校验
    if (mat.empty())
    {
        std::cerr << "[ERROR] 输入 Mat 必须是 2592×1944 尺寸！" << std::endl;
        return -1;
    }

    if (!frame)
    {
        std::cerr << "[ERROR] AVFrame** 指针不能为空！" << std::endl;
        return -1;
    }

    // 2. 计算降采样尺寸
    const int target_height = ctx->decoder_config.height;
    double scale = static_cast<double>(target_height) / mat.rows; // 缩放比例
    int target_width = static_cast<int>(mat.cols * scale);        // 目标宽度：960
    cv::Size target_size(target_width, target_height);

    // 3. 降采样：2592×1944 → 960×720（INTER_AREA 适合降采样，画质损失最小）
    cv::Mat dst_mat = mat;
    // resize(mat, dst_mat, target_size, 0, 0, cv::INTER_AREA);

    // 4. 初始化 AVFrame（函数内分配内存，调用方后续释放）
    *frame = av_frame_alloc();
    if (!*frame)
    {
        std::cerr << "[ERROR] AVFrame 分配失败！" << std::endl;
        return -1;
    }

    // 5. 配置 AVFrame 参数
    (*frame)->width = ctx->decoder_config.width;
    (*frame)->height = ctx->decoder_config.height;
    (*frame)->format = AV_PIX_FMT_YUV420P;
    (*frame)->pts = AV_NOPTS_VALUE;

    // 6. 分配 AVFrame 缓冲区（存储 YUV 数据）
    int ret = av_frame_get_buffer(*frame, 0);
    if (ret < 0)
    {
        char errbuf[1024];
        av_strerror(ret, errbuf, sizeof(errbuf));
        std::cerr << "[ERROR] AVFrame 缓冲区分配失败：" << errbuf << std::endl;
        av_frame_free(frame); // 分配失败，释放已分配的 AVFrame
        return -1;
    }

    // 7. 初始化缩放上下文（BGR → YUV420P，格式转换核心）
    // SwsContext *sws_ctx = sws_getContext(
    //     dst_mat.cols, dst_mat.rows, AV_PIX_FMT_BGR24,    // 输入：BGR 格式（OpenCV 默认）
    //     target_width, target_height, AV_PIX_FMT_YUV420P, // 输出：YUV420P 格式
    //     SWS_BILINEAR, NULL, NULL, NULL                   // 插值方法：平衡速度和画质
    // );

    SwsContext *sws_ctx = ctx->mat_sws_ctx;
    if (!sws_ctx)
    {
        std::cerr << "[ERROR] 缩放上下文（sws_ctx）初始化失败！" << std::endl;
        av_frame_free(frame);
        return -1;
    }

    // 8. 格式转换 + 数据填充到 AVFrame
    const uint8_t *src_data[1] = {dst_mat.data};    // OpenCV Mat 数据指针（BGR）
    const int src_linesize[1] = {dst_mat.cols * 3}; // BGR 每行字节数（width × 3 通道）
    sws_scale(sws_ctx,
        src_data, src_linesize, 0, dst_mat.rows, // 输入数据：降采样后的 BGR 图像
        (*frame)->data, (*frame)->linesize       // 输出数据：填充到 AVFrame（YUV420P）
    );

    // 9. 释放临时资源（缩放上下文）
    sws_freeContext(sws_ctx);

    return 0;
}


int process_image_frame_distance(VideoProcessContext *ctx,
                                    ImageFrame *frame,
                                    double *x,
                                    double *y,
                                    double *z,
                                    volatile int *count)
{
    cv::Mat img;
    int ret = h264_frame_to_mat_ctx(ctx, frame, img);
    if (ret < 0)
    {
        return -1;
    }

    // 4. 检查解码结果
    if (img.empty())
    {
        std::cerr << "解码失败！数据大小：" << std::endl;
        return -1;
    }

//     // 5. 图像处理流程
//     cv::Mat result_image;
//     std::vector<DetectedMarker> result_markers;
//     circle_detect(ctx, img, result_image, result_markers);
//     *count = result_markers.size();
//     // std::cout << "--- 标志点 count: " << *count << " ---" << std::endl;

//     int i = 0;

//     // LJH 定义一个最大安全容量,fangzhi nei cun xie lou 
//     const int MAX_MARKERS = 10; 

//     for (const auto &marker : result_markers)
//     {

//         // LJH 防爆检查：如果检测到的数量超过了数组能装的上限，立刻停止写入！
//         if (i >= MAX_MARKERS) {
//             printf("[WARN] 检测到大量异常圆 (%d 个)，已强制截断以防内存越界！\n", (int)result_markers.size());
//             break; 
//         }


//         // 二维信息
//         //  std::cout << "--- 标志点 ID: " << marker.id << " ---" << std::endl;
//         //  std::cout << "  椭圆中心: (" << marker.center.x << ", " << marker.center.y << ")" << std::endl;
//         //  std::cout << "  长轴/短轴: " << marker.major_axis << " / " << marker.minor_axis << " 像素" << std::endl;
//         //  std::cout << "  轴比: " << marker.axis_ratio << std::endl;
//         //  std::cout << "  拟合误差: " << marker.fit_error << " 像素" << std::endl;

//         // 三维信息
//         if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size())
//         {
//             const CirclePose &pose = marker.poses[marker.best_pose_idx];
//             // std::cout << "  3D位置: [" << pose.position.transpose() << "] m" << std::endl;//单解

//             x[i] = pose.position(0);
//             y[i] = pose.position(1);
//             z[i] = pose.position(2);
//             i++;

//             // std::cout << "  法向量: [" << pose.normal.transpose() << "]" << std::endl;
//             // std::cout << "  重投影误差: " << pose.reprojection_error << std::endl;

//             // // 输出所有解
//             // std::cout << "  共 " << marker.poses.size() << " 个位姿解:" << std::endl;
//             // for (size_t i = 0; i < marker.poses.size(); ++i) {
//             //     const auto& p = marker.poses[i];
//             //     std::cout << "    解" << i + 1 << ": pos=[" << p.position.transpose()
//             //         << "], err=" << p.reprojection_error;
//             //     if ((int)i == marker.best_pose_idx) std::cout << " [最佳]";
//             //     std::cout << std::endl;
//             // }
//         }
//         // std::cout << std::endl;
//     }

//     // 6. 转换为 AVFrame
//     ret = mat_to_avframe(result_image, &frame->avframe);
//     // ret = mat_to_avframe(img, &frame->avframe);
//     if (ret != 0)
//     {
//         std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
//         return -1;
//     }

//     return 0;

// LJH --------------------------------------------------------------------
// 5. 图像处理流程
    cv::Mat result_image;
    std::vector<DetectedMarker> result_markers;
    circle_detect(ctx, img, result_image, result_markers);

    // 🚀 核心修复：严禁使用 x[i] 越界操作！改为单目标安全更新
    *count = 0; // 默认没有有效数据
    
    static int warn_count = 0;

    if (!result_markers.empty())
    {
        // 💡 工业级抗干扰逻辑：如果圆圈数量异常多（比如大于 5 个），说明是噪点或反光
        // 我们直接跳过位移计算，防止机器人的位移数据“乱飞”
        if (result_markers.size() > 5) {
            if (++warn_count % 30 == 0)
            {
                printf("[WARN] 画面受干扰，检测到 %d 个噪点圆，近期帧放弃位移更新。\n", (int)result_markers.size());
            }
        } 
        else 
        {
            // 正常情况下，我们只取最稳定、最明显的第一个圆
            const auto &marker = result_markers[0];
            
            if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size())
            {
                const CirclePose &pose = marker.poses[marker.best_pose_idx];
                
                // 💥 绝对安全的写法：只操作指针本身，绝不加索引！
                *x = pose.position(0);
                *y = pose.position(1);
                *z = pose.position(2);
                
                *count = 1; // 告诉 MQTT 线程，我们拿到了 1 个最新有效数据
            }
        }
    }

    // 6. 转换为 AVFrame (保留上一轮的安全回退逻辑)
    if (!result_image.empty()) {
        ret = mat_to_avframe(result_image, &frame->avframe);
    } else {
        ret = mat_to_avframe(img, &frame->avframe);
    }

    if (ret != 0)
    {
        std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
        return -1;
    }

    return 0;

}

#ifdef __cplusplus
}
#endif
