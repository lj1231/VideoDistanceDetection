#include "video_net_process.h"
#include "image_process.h"
#include "CircleDetector.h"
#include <opencv2/opencv.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <iostream>
#include <utility>
#include <sys/time.h>
#include <time.h>

namespace {

static int64_t make_realtime_timestamp(char *buf, size_t buf_size)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);

    int64_t wall_ts_ms = (int64_t)tv.tv_sec * 1000LL + (int64_t)(tv.tv_usec / 1000);

    if (buf && buf_size > 0)
    {
        struct tm tm_now;
        localtime_r(&tv.tv_sec, &tm_now);

        // 格式：YYYY-MM-DD HH:MM:SS.mmm
        snprintf(buf, buf_size,
                 "%04d-%02d-%02d %02d:%02d:%02d.%03ld",
                 tm_now.tm_year + 1900,
                 tm_now.tm_mon + 1,
                 tm_now.tm_mday,
                 tm_now.tm_hour,
                 tm_now.tm_min,
                 tm_now.tm_sec,
                 tv.tv_usec / 1000);
    }

    return wall_ts_ms;
}





static int64_t draw_realtime_timestamp_top_right(cv::Mat &image, char *out_time_str, size_t out_time_str_size)
{
    char timestamp[64] = {0};
    int64_t wall_ts_ms = make_realtime_timestamp(timestamp, sizeof(timestamp));

    if (out_time_str && out_time_str_size > 0)
    {
        snprintf(out_time_str, out_time_str_size, "%s", timestamp);
    }

    if (image.empty())
    {
        return wall_ts_ms;
    }

    const int font_face = cv::FONT_HERSHEY_SIMPLEX;
    const double font_scale = 1.0;
    const int thickness = 2;
    const int margin_right = 16;
    const int margin_top = 18;

    int baseline = 0;
    cv::Size text_size = cv::getTextSize(timestamp,
                                         font_face,
                                         font_scale,
                                         thickness,
                                         &baseline);

    int x = image.cols - text_size.width - margin_right;
    int y = margin_top + text_size.height;
    if (x < 5) x = 5;
    if (y < text_size.height + 5) y = text_size.height + 5;

    cv::Point org(x, y);

    // 先画一层黑色描边/阴影，保证亮背景下红色时间戳仍然清晰。
    cv::putText(image,
                timestamp,
                cv::Point(org.x + 2, org.y + 2),
                font_face,
                font_scale,
                cv::Scalar(0, 0, 0),
                thickness + 2,
                cv::LINE_AA);

    // 红色时间戳，BGR=(0,0,255)。
    cv::putText(image,
                timestamp,
                org,
                font_face,
                font_scale,
                cv::Scalar(0, 0, 255),
                thickness,
                cv::LINE_AA);

    return wall_ts_ms;
}

static cv::Mat make_camera_matrix(VideoProcessContext *ctx)
{
    return (cv::Mat_<double>(3, 3) <<
        ctx->detect_config.fx, 0, ctx->detect_config.cx,
        0, ctx->detect_config.fy, ctx->detect_config.cy,
        0, 0, 1);
}

static DetectorParams make_detector_params(VideoProcessContext *ctx)
{
    DetectorParams params;
    params.min_axis_length = ctx->detect_config.min_axis_length;
    params.max_axis_length = ctx->detect_config.max_axis_length;
    params.min_axis_ratio = ctx->detect_config.min_axis_ratio;
    params.fit_error_thresh = ctx->detect_config.fit_error_thresh;
    params.min_contour_points = (int)ctx->detect_config.min_contour_points;
    params.marker_radius = ctx->detect_config.marker_radius;
    params.check_coding_dot = ctx->detect_config.check_coding_dot != 0;
    params.canny_low_thresh = ctx->detect_config.canny_low_thresh;
    params.canny_high_thresh = ctx->detect_config.canny_high_thresh;
    return params;
}

static double clamp_double(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static cv::Rect roi_to_rect(const MeasureROI &roi, int image_w, int image_h)
{
    double nx = clamp_double(roi.norm_x, 0.0, 1.0);
    double ny = clamp_double(roi.norm_y, 0.0, 1.0);
    double nw = clamp_double(roi.norm_w, 0.0, 1.0);
    double nh = clamp_double(roi.norm_h, 0.0, 1.0);

    int x = (int)std::round(nx * image_w);
    int y = (int)std::round(ny * image_h);
    int w = (int)std::round(nw * image_w);
    int h = (int)std::round(nh * image_h);

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= image_w) x = image_w - 1;
    if (y >= image_h) y = image_h - 1;
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (x + w > image_w) w = image_w - x;
    if (y + h > image_h) h = image_h - y;

    return cv::Rect(x, y, w, h);
}

static std::vector<MeasureROI> copy_active_rois(VideoProcessContext *ctx, int image_w, int image_h)
{
    std::vector<MeasureROI> active_rois;

    pthread_mutex_lock(&ctx->roi_mutex);
    int n = ctx->roi_count;
    if (n > MAX_MEASURE_ROIS) n = MAX_MEASURE_ROIS;
    for (int i = 0; i < n; ++i)
    {
        if (ctx->rois[i].enabled)
        {
            active_rois.push_back(ctx->rois[i]);
        }
    }
    pthread_mutex_unlock(&ctx->roi_mutex);

    // 没有前端测点框时，默认整幅图像为一个测点框。
    if (active_rois.empty())
    {
        MeasureROI full_roi;
        std::memset(&full_roi, 0, sizeof(full_roi));
        full_roi.id = 0;
        full_roi.enabled = 1;
        full_roi.norm_x = 0.0;
        full_roi.norm_y = 0.0;
        full_roi.norm_w = 1.0;
        full_roi.norm_h = 1.0;
        active_rois.push_back(full_roi);
    }

    (void)image_w;
    (void)image_h;
    return active_rois;
}

static double marker_area(const DetectedMarker &m)
{
    return (double)m.major_axis * (double)m.minor_axis;
}

static int select_largest_marker(const std::vector<DetectedMarker> &markers)
{
    if (markers.empty()) return -1;
    int best = 0;
    double best_area = marker_area(markers[0]);
    for (int i = 1; i < (int)markers.size(); ++i)
    {
        double area = marker_area(markers[i]);
        if (area > best_area)
        {
            best_area = area;
            best = i;
        }
    }
    return best;
}

static double point_to_ellipse_distance(const cv::Point2f& pt, const cv::RotatedRect& ellipse)
{
    cv::Point2f center = ellipse.center;
    cv::Size2f size = ellipse.size;
    double a = std::max(size.width, 1.0f) / 2.0;
    double b = std::max(size.height, 1.0f) / 2.0;
    double angle = ellipse.angle * CV_PI / 180.0;

    double dx = pt.x - center.x;
    double dy = pt.y - center.y;
    double x_rot = dx * std::cos(angle) + dy * std::sin(angle);
    double y_rot = -dx * std::sin(angle) + dy * std::cos(angle);

    double distance = (x_rot * x_rot) / (a * a) + (y_rot * y_rot) / (b * b) - 1.0;
    return std::fabs(distance);
}

static double calc_reprojection_error_for_pose(const CirclePose& pose,
                                               const cv::RotatedRect& ellipse,
                                               const cv::Mat& K,
                                               double radius)
{
    const int num_samples = 72;
    double fx = K.at<double>(0, 0);
    double fy = K.at<double>(1, 1);
    double cx = K.at<double>(0, 2);
    double cy = K.at<double>(1, 2);

    Eigen::Vector3d pos = pose.position.cast<double>();
    Eigen::Vector3d normal = pose.normal.cast<double>();
    if (normal.norm() < 1e-9 || pos.z() <= 0)
    {
        return 1e10;
    }
    normal.normalize();

    Eigen::Vector3d ref(1.0, 0.0, 0.0);
    if (std::fabs(normal.dot(ref)) > 0.9)
    {
        ref = Eigen::Vector3d(0.0, 1.0, 0.0);
    }

    Eigen::Vector3d x_axis = normal.cross(ref);
    if (x_axis.norm() < 1e-9)
    {
        return 1e10;
    }
    x_axis.normalize();
    Eigen::Vector3d y_axis = normal.cross(x_axis);
    y_axis.normalize();

    double total_error = 0.0;
    int valid_count = 0;

    for (int i = 0; i < num_samples; ++i)
    {
        double theta = 2.0 * CV_PI * i / num_samples;
        Eigen::Vector3d p_local = radius * (std::cos(theta) * x_axis + std::sin(theta) * y_axis);
        Eigen::Vector3d p_world = pos + p_local;
        if (p_world.z() <= 0) continue;

        double u = fx * (p_world.x() / p_world.z()) + cx;
        double v = fy * (p_world.y() / p_world.z()) + cy;
        total_error += point_to_ellipse_distance(cv::Point2f((float)u, (float)v), ellipse);
        valid_count++;
    }

    if (valid_count < 5) return 1e10;
    return total_error / valid_count;
}

static int select_best_pose_by_reprojection(std::vector<CirclePose> &poses,
                                            const cv::RotatedRect &ellipse,
                                            const cv::Mat &K,
                                            double radius)
{
    if (poses.empty()) return -1;
    int best_idx = 0;
    double best_error = 1e10;
    for (int i = 0; i < (int)poses.size(); ++i)
    {
        double err = calc_reprojection_error_for_pose(poses[i], ellipse, K, radius);
        poses[i].reprojection_error = err;
        if (err < best_error)
        {
            best_error = err;
            best_idx = i;
        }
    }
    return best_idx;
}

static void offset_marker_to_full_image(DetectedMarker &marker, const cv::Rect &roi_rect)
{
    marker.ellipse.center.x += (float)roi_rect.x;
    marker.ellipse.center.y += (float)roi_rect.y;
    marker.center = marker.ellipse.center;
}

static std::vector<MeasureROI> copy_active_rois_no_default(VideoProcessContext *ctx)
{
    std::vector<MeasureROI> active_rois;

    pthread_mutex_lock(&ctx->roi_mutex);
    int n = ctx->roi_count;
    if (n > MAX_MEASURE_ROIS) n = MAX_MEASURE_ROIS;
    for (int i = 0; i < n; ++i)
    {
        if (ctx->rois[i].enabled)
        {
            active_rois.push_back(ctx->rois[i]);
        }
    }
    pthread_mutex_unlock(&ctx->roi_mutex);

    return active_rois;
}

static bool point_in_rect(const cv::Point2f &pt, const cv::Rect &rect)
{
    return pt.x >= rect.x && pt.x <= rect.x + rect.width &&
           pt.y >= rect.y && pt.y <= rect.y + rect.height;
}

static int circle_detect_full_then_filter_by_rois(VideoProcessContext *ctx,
                                                  const cv::Mat &origin_image,
                                                  cv::Mat &result_image,
                                                  std::vector<DetectedMarker> &selected_markers)
{
    // v7.5：边缘端只负责全图检测与位姿解算，上传所有有效椭圆靶标。
    // 测点框 ROI 的保存、恢复、筛选全部迁移到服务器端。
    selected_markers.clear();
    result_image = origin_image.clone();

    if (origin_image.empty())
    {
        std::cerr << "[FULL] 输入图像为空" << std::endl;
        return -1;
    }

    cv::Mat K = make_camera_matrix(ctx);
    DetectorParams params = make_detector_params(ctx);
    CircleMarkerDetector detector(K, params);

    std::vector<DetectedMarker> all_markers = detector.detectAndEstimatePose(origin_image);

    cv::Mat drawn = detector.drawResults(origin_image, all_markers, true);
    if (!drawn.empty())
    {
        result_image = drawn;
    }
    else
    {
        result_image = origin_image.clone();
    }

    for (const auto &marker : all_markers)
    {
        if ((int)selected_markers.size() >= MAX_DISTANCE_RESULTS)
        {
            break;
        }
        if (!marker.is_valid)
        {
            continue;
        }
        if (marker.best_pose_idx < 0 || marker.best_pose_idx >= (int)marker.poses.size())
        {
            continue;
        }
        selected_markers.push_back(marker);
    }

    return 0;
}
} // namespace

#ifdef __cplusplus
extern "C"
{
#endif

int circle_detect(VideoProcessContext *ctx,
                cv::Mat origin_image,
                cv::Mat &result_image,
                std::vector<DetectedMarker> &result_markers)
{
    cv::Mat K = make_camera_matrix(ctx);
    DetectorParams params = make_detector_params(ctx);

    CircleMarkerDetector detector(K, params);
    cv::Mat image = origin_image.clone();
    if (image.empty())
    {
        std::cerr << "无法读取图像: " << std::endl;
        return -1;
    }

    result_markers = detector.detectAndEstimatePose(image);
    result_image = detector.drawResults(image, result_markers, true);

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




// int process_image_frame_distance(VideoProcessContext *ctx,
//                                     ImageFrame *frame,
//                                     double *x,
//                                     double *y,
//                                     double *z,
//                                     volatile int *count)
// {
//     if (!ctx || !frame || !x || !y || !z || !count)
//     {
//         return -1;
//     }

//     cv::Mat img;
//     int ret = h264_frame_to_mat_ctx(ctx, frame, img);
//     if (ret < 0 || img.empty())
//     {
//         static int decode_fail_log_count = 0;
//         if ((++decode_fail_log_count % 20) == 1)
//         {
//             printf("[image] decode failed, fn=%d packet_size=%zu ret=%d\n",
//                    frame->frame_number,
//                    frame->size,
//                    ret);
//             fflush(stdout);
//         }
//         return -1;
//     }

//     cv::Mat result_image;
//     std::vector<DetectedMarker> result_markers;

//     ret = circle_detect_full_then_filter_by_rois(ctx, img, result_image, result_markers);
//     if (ret != 0)
//     {
//         result_image = img;
//         result_markers.clear();
//     }

//     *count = 0;
//     int write_idx = 0;

//     for (const auto &marker : result_markers)
//     {
//         if (write_idx >= MAX_DISTANCE_RESULTS)
//         {
//             break;
//         }

//         if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size())
//         {
//             const CirclePose &pose = marker.poses[marker.best_pose_idx];

//             x[write_idx] = pose.position(0);
//             y[write_idx] = pose.position(1);
//             z[write_idx] = pose.position(2);

//             ctx->distance[write_idx].id = marker.id;
//             ctx->distance[write_idx].pixel_x = marker.center.x;
//             ctx->distance[write_idx].pixel_y = marker.center.y;
//             ctx->distance[write_idx].zplacement = pose.position(2);
//             ctx->distance[write_idx].valid = 1;
//             snprintf(ctx->distance[write_idx].unit, sizeof(ctx->distance[write_idx].unit), "m");

//             write_idx++;
//         }
//     }

//     *count = write_idx;

//     char frame_time_str[64] = {0};
//     int64_t frame_timestamp = 0;

//     if (!result_image.empty())
//     {
//         frame_timestamp = draw_realtime_timestamp_top_right(result_image, frame_time_str, sizeof(frame_time_str));
//         ret = mat_to_avframe(result_image, &frame->avframe);
//     }
//     else
//     {
//         frame_timestamp = draw_realtime_timestamp_top_right(img, frame_time_str, sizeof(frame_time_str));
//         ret = mat_to_avframe(img, &frame->avframe);
//     }

//     if (ret != 0)
//     {
//         std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
//         return -1;
//     }

//     ctx->frame_timestamp = frame_timestamp;
//     snprintf(ctx->frame_time_str, sizeof(ctx->frame_time_str), "%s", frame_time_str);

//     return 0;
// }


int process_image_frame_distance(VideoProcessContext *ctx,
                                    ImageFrame *frame,
                                    double *x,
                                    double *y,
                                    double *z,
                                    volatile int *count)
{
    if (!ctx || !frame || !x || !y || !z || !count)
    {
        return -1;
    }

    cv::Mat img;
    int ret = h264_frame_to_mat_ctx(ctx, frame, img);
    if (ret < 0 || img.empty())
    {
        static int decode_fail_log_count = 0;
        if ((++decode_fail_log_count % 20) == 1)
        {
            printf("[image] decode failed, fn=%d packet_size=%zu ret=%d\n",
                   frame->frame_number,
                   frame->size,
                   ret);
        }
        return -1;
    }

    cv::Mat result_image;
    std::vector<DetectedMarker> result_markers;

    // ============================
    // 1. 检测椭圆 + 位姿
    // ============================
    ret = circle_detect_full_then_filter_by_rois(ctx, img, result_image, result_markers);
    if (ret != 0)
    {
        result_image = img;
        result_markers.clear();
    }

    // ============================
    // 2. ⭐新增：按椭圆面积排序（核心修改）
    // ============================
    std::sort(result_markers.begin(), result_markers.end(),
        [](const DetectedMarker &a, const DetectedMarker &b)
        {
            double area_a = a.major_axis * a.minor_axis;
            double area_b = b.major_axis * b.minor_axis;
            return area_a > area_b;   // 大的优先
        });

    // ============================
    // 3. 写入输出（MQTT上传顺序已保证）
    // ============================
    *count = 0;
    int write_idx = 0;

    for (const auto &marker : result_markers)
    {
        if (write_idx >= MAX_DISTANCE_RESULTS)
        {
            break;
        }

        if (marker.best_pose_idx >= 0 &&
            marker.best_pose_idx < (int)marker.poses.size())
        {
            const CirclePose &pose = marker.poses[marker.best_pose_idx];

            x[write_idx] = pose.position(0);
            y[write_idx] = pose.position(1);
            z[write_idx] = pose.position(2);

            ctx->distance[write_idx].id = marker.id;
            ctx->distance[write_idx].pixel_x = marker.center.x;
            ctx->distance[write_idx].pixel_y = marker.center.y;
            ctx->distance[write_idx].zplacement = pose.position(2);
            ctx->distance[write_idx].valid = 1;
            snprintf(ctx->distance[write_idx].unit,
                     sizeof(ctx->distance[write_idx].unit),
                     "m");

            write_idx++;
        }
    }

    *count = write_idx;

    // ============================
    // 4. 时间戳 + 编码
    // ============================
    char frame_time_str[64] = {0};
    int64_t frame_timestamp = 0;

    if (!result_image.empty())
    {
        frame_timestamp = draw_realtime_timestamp_top_right(
            result_image, frame_time_str, sizeof(frame_time_str));

        ret = mat_to_avframe(result_image, &frame->avframe);
    }
    else
    {
        frame_timestamp = draw_realtime_timestamp_top_right(
            img, frame_time_str, sizeof(frame_time_str));

        ret = mat_to_avframe(img, &frame->avframe);
    }

    if (ret != 0)
    {
        std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
        return -1;
    }

    ctx->frame_timestamp = frame_timestamp;
    snprintf(ctx->frame_time_str,
             sizeof(ctx->frame_time_str),
             "%s",
             frame_time_str);

    return 0;
}

#ifdef __cplusplus
}
#endif