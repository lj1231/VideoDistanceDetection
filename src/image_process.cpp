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

static void make_realtime_timestamp(char *buf, size_t buf_size)
{
    if (!buf || buf_size == 0)
    {
        return;
    }

    struct timeval tv;
    gettimeofday(&tv, NULL);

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


static uint64_t latency_mono_time_us_cpp(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

static double us_to_ms_double(uint64_t us)
{
    return (double)us / 1000.0;
}

static uint64_t safe_elapsed_us(uint64_t begin_us, uint64_t end_us)
{
    return (end_us >= begin_us) ? (end_us - begin_us) : 0;
}

static void draw_realtime_timestamp_top_right(cv::Mat &image)
{
    if (image.empty())
    {
        return;
    }

    char timestamp[64] = {0};
    make_realtime_timestamp(timestamp, sizeof(timestamp));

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

    // 1. 始终执行全图检测和全图位姿估计。
    //    这样视频画面可以显示所有椭圆，检测不再受 ROI 裁剪影响。
    std::vector<DetectedMarker> all_markers = detector.detectAndEstimatePose(origin_image);

    // 2. 读取前端下发的测点框。注意：这里不再自动生成 P0(full)。
    //    如果没有测点框，selected_markers 保持为空，后续 MQTT 不会发布位置数据。
    std::vector<MeasureROI> rois = copy_active_rois_no_default(ctx);

    // 3. 先把测点框画到结果图上，便于前端视频观察。
    cv::Mat overlay = origin_image.clone();
    std::vector<std::pair<MeasureROI, cv::Rect>> valid_rois;
    valid_rois.reserve(rois.size());
    for (const auto &roi : rois)
    {
        cv::Rect rect = roi_to_rect(roi, origin_image.cols, origin_image.rows);
        if (rect.width < 5 || rect.height < 5)
        {
            continue;
        }
        valid_rois.push_back(std::make_pair(roi, rect));
        cv::rectangle(overlay, rect, cv::Scalar(255, 0, 255), 2);
        std::string roi_text = "P" + std::to_string(roi.id);
        cv::putText(overlay, roi_text,
                    cv::Point(rect.x + 5, std::max(rect.y + 20, 20)),
                    cv::FONT_HERSHEY_SIMPLEX, 0.6,
                    cv::Scalar(255, 0, 255), 2);
    }

    // 4. 在视频画面上始终绘制全图检测到的所有椭圆。
    cv::Mat drawn = detector.drawResults(overlay, all_markers, true);
    if (!drawn.empty())
    {
        result_image = drawn;
    }
    else
    {
        result_image = overlay;
    }

    // 5. 没有测点框时：不产生位置数据。
    if (rois.empty())
    {
        return 0;
    }

    // 6. 有测点框时：只选择椭圆中心落入测点框内部的椭圆，作为 MQTT 位置数据。
    //    每个测点框默认最多输出一个椭圆，取该框内面积最大的有效椭圆。
    //    这样曲线中的 id 与前端测点 P{id} 一一对应，避免同一测点一帧内出现多条重复曲线。
    for (size_t r = 0; r < valid_rois.size() && selected_markers.size() < MAX_DISTANCE_RESULTS; ++r)
    {
        const MeasureROI &roi = valid_rois[r].first;
        const cv::Rect &rect = valid_rois[r].second;

        int best_idx = -1;
        double best_area = -1.0;
        for (int i = 0; i < (int)all_markers.size(); ++i)
        {
            const DetectedMarker &marker = all_markers[i];
            if (!marker.is_valid)
            {
                continue;
            }
            if (marker.best_pose_idx < 0 || marker.best_pose_idx >= (int)marker.poses.size())
            {
                continue;
            }
            if (!point_in_rect(marker.center, rect))
            {
                continue;
            }

            double area = marker_area(marker);
            if (area > best_area)
            {
                best_area = area;
                best_idx = i;
            }
        }

        if (best_idx >= 0)
        {
            DetectedMarker selected = all_markers[best_idx];
            selected.id = roi.id;
            selected_markers.push_back(selected);
        }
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

    const uint64_t t_total_begin = latency_mono_time_us_cpp();
    const double capture_age_before_ms = frame->timestamp > 0
        ? us_to_ms_double(safe_elapsed_us(frame->timestamp, t_total_begin))
        : -1.0;

    cv::Mat img;
    uint64_t t_decode_begin = latency_mono_time_us_cpp();
    int ret = h264_frame_to_mat_ctx(ctx, frame, img);
    uint64_t t_decode_end = latency_mono_time_us_cpp();

    if (ret < 0)
    {
        static int decode_fail_log_count = 0;
        if ((++decode_fail_log_count % 20) == 1)
        {
            printf("[LAT][image][decode_fail] fn=%d packet_size=%zu cap_age_before=%.2fms decode=%.2fms ret=%d\n",
                   frame->frame_number,
                   frame->size,
                   capture_age_before_ms,
                   us_to_ms_double(safe_elapsed_us(t_decode_begin, t_decode_end)),
                   ret);
            fflush(stdout);
        }
        return -1;
    }

    if (img.empty())
    {
        static int empty_img_log_count = 0;
        if ((++empty_img_log_count % 20) == 1)
        {
            printf("[LAT][image][empty] fn=%d packet_size=%zu cap_age_before=%.2fms decode=%.2fms\n",
                   frame->frame_number,
                   frame->size,
                   capture_age_before_ms,
                   us_to_ms_double(safe_elapsed_us(t_decode_begin, t_decode_end)));
            fflush(stdout);
        }
        std::cerr << "解码失败！数据大小：" << std::endl;
        return -1;
    }

    cv::Mat result_image;
    std::vector<DetectedMarker> result_markers;

    uint64_t t_detect_begin = latency_mono_time_us_cpp();
    ret = circle_detect_full_then_filter_by_rois(ctx, img, result_image, result_markers);
    uint64_t t_detect_end = latency_mono_time_us_cpp();
    if (ret != 0)
    {
        result_image = img;
        result_markers.clear();
    }

    *count = 0;
    int write_idx = 0;

    for (const auto &marker : result_markers)
    {
        if (write_idx >= MAX_DISTANCE_RESULTS)
        {
            break;
        }

        if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size())
        {
            const CirclePose &pose = marker.poses[marker.best_pose_idx];

            x[write_idx] = pose.position(0);
            y[write_idx] = pose.position(1);
            z[write_idx] = pose.position(2);

            // 同时写入 id 和 z，video_net_process.c 会继续补 timestamp / x / y / z。
            ctx->distance[write_idx].id = marker.id;
            ctx->distance[write_idx].zplacement = pose.position(2);
            ctx->distance[write_idx].valid = 1;
            snprintf(ctx->distance[write_idx].unit, sizeof(ctx->distance[write_idx].unit), "m");

            write_idx++;
        }
    }

    *count = write_idx;

    uint64_t t_convert_begin = latency_mono_time_us_cpp();
    if (!result_image.empty())
    {
        draw_realtime_timestamp_top_right(result_image);
        ret = mat_to_avframe(result_image, &frame->avframe);
    }
    else
    {
        draw_realtime_timestamp_top_right(img);
        ret = mat_to_avframe(img, &frame->avframe);
    }
    uint64_t t_convert_end = latency_mono_time_us_cpp();

    if (ret != 0)
    {
        std::cerr << "转换失败（错误码：" << ret << ")" << std::endl;
        return -1;
    }

    const uint64_t t_total_end = latency_mono_time_us_cpp();
    const double capture_age_after_ms = frame->timestamp > 0
        ? us_to_ms_double(safe_elapsed_us(frame->timestamp, t_total_end))
        : -1.0;
    const double decode_ms = us_to_ms_double(safe_elapsed_us(t_decode_begin, t_decode_end));
    const double detect_ms = us_to_ms_double(safe_elapsed_us(t_detect_begin, t_detect_end));
    const double convert_ms = us_to_ms_double(safe_elapsed_us(t_convert_begin, t_convert_end));
    const double total_ms = us_to_ms_double(safe_elapsed_us(t_total_begin, t_total_end));

    static int image_latency_log_count = 0;
    image_latency_log_count++;

    // 正常情况下每 50 帧打印一次；如果某一帧明显慢，也立即打印，方便定位突发延迟。
    if ((image_latency_log_count % 50) == 0 || total_ms > 120.0 || capture_age_after_ms > 500.0)
    {
        printf("[LAT][image] fn=%d packet=%zu img=%dx%d cap_age_in=%.2fms cap_age_out=%.2fms "
               "decode=%.2fms detect_filter=%.2fms draw_ts_convert=%.2fms total=%.2fms markers=%zu count=%d\n",
               frame->frame_number,
               frame->size,
               img.cols,
               img.rows,
               capture_age_before_ms,
               capture_age_after_ms,
               decode_ms,
               detect_ms,
               convert_ms,
               total_ms,
               result_markers.size(),
               (int)(*count));
        fflush(stdout);
    }

    return 0;
}

#ifdef __cplusplus
}
#endif
