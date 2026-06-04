#include "CircleDetector.h"

CircleMarkerDetector::CircleMarkerDetector(const cv::Mat& camera_matrix,
    const DetectorParams& params)
    : params_(params) {
    setCameraMatrix(camera_matrix);
}

void CircleMarkerDetector::setCameraMatrix(const cv::Mat& camera_matrix) {
    camera_matrix.convertTo(K_, CV_64F);
}

void CircleMarkerDetector::setParams(const DetectorParams& params) {
    params_ = params;
}

void CircleMarkerDetector::setMarkerRadius(double radius) {
    params_.marker_radius = radius;
}

cv::Mat CircleMarkerDetector::preprocessImage(const cv::Mat& image) {
    // cv::Mat gray;
    // if (image.channels() == 3) {
    //     cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);
    // }
    // else {
    //     gray = image.clone();
    // }

    cv::Mat blurred;
    cv::GaussianBlur(image, blurred,
        cv::Size(params_.gaussian_kernel_size, params_.gaussian_kernel_size), 0);
    return blurred;
}

cv::Mat CircleMarkerDetector::extractEdges(const cv::Mat& preprocessed) {
    cv::Mat edges;
    cv::Canny(preprocessed, edges, params_.canny_low_thresh, params_.canny_high_thresh);
    return edges;
}

double CircleMarkerDetector::pointToEllipseDistance(const cv::Point& pt,
    const cv::RotatedRect& ellipse) {
    cv::Point2f center = ellipse.center;
    cv::Size2f size = ellipse.size;
    double a = size.width / 2.0;
    double b = size.height / 2.0;
    double angle = ellipse.angle * CV_PI / 180.0;

    double dx = pt.x - center.x;
    double dy = pt.y - center.y;
    double x_rot = dx * cos(angle) + dy * sin(angle);
    double y_rot = -dx * sin(angle) + dy * cos(angle);

    double distance = (x_rot * x_rot) / (a * a) + (y_rot * y_rot) / (b * b) - 1.0;
    return fabs(distance);
}

double CircleMarkerDetector::calcEllipseFitError(const std::vector<cv::Point>& contour,
    const cv::RotatedRect& ellipse) {
    cv::Point2f ellipse_center = ellipse.center;
    cv::Size2f ellipse_size = ellipse.size;
    double semi_major = ellipse_size.width / 2.0;
    double semi_minor = ellipse_size.height / 2.0;
    double angle_rad = ellipse.angle * CV_PI / 180.0;

    double cos_theta = cos(angle_rad);
    double sin_theta = sin(angle_rad);
    double A = (cos_theta * cos_theta) / (semi_major * semi_major) +
        (sin_theta * sin_theta) / (semi_minor * semi_minor);
    double B = 2 * cos_theta * sin_theta *
        (1.0 / (semi_major * semi_major) - 1.0 / (semi_minor * semi_minor));
    double C = (sin_theta * sin_theta) / (semi_major * semi_major) +
        (cos_theta * cos_theta) / (semi_minor * semi_minor);
    double D = -2 * A * ellipse_center.x - B * ellipse_center.y;
    double E = -B * ellipse_center.x - 2 * C * ellipse_center.y;
    double F = A * ellipse_center.x * ellipse_center.x +
        B * ellipse_center.x * ellipse_center.y +
        C * ellipse_center.y * ellipse_center.y - 1.0;

    double total_error = 0.0;
    int point_count = contour.size();
    for (const auto& pt : contour) {
        double x = pt.x;
        double y = pt.y;
        double numerator = fabs(A * x * x + B * x * y + C * y * y + D * x + E * y + F);
        double denominator = sqrt(pow(2 * A * x + B * y + D, 2) + pow(B * x + 2 * C * y + E, 2));
        double distance = (denominator < 1e-6) ? numerator : (numerator / denominator);
        total_error += distance;
    }

    return total_error / point_count;
}

cv::RotatedRect CircleMarkerDetector::fitEllipseFromNPoints(const std::vector<cv::Point>& points,
    bool& fit_success) {
    fit_success = false;
    int n = points.size();
    if (n < 5) {
        return cv::RotatedRect();
    }

    // ���ݹ�һ��
    cv::Point2d mean(0, 0);
    double max_dist = 0;
    for (const auto& pt : points) {
        mean.x += pt.x;
        mean.y += pt.y;
    }
    mean.x /= n;
    mean.y /= n;
    for (const auto& pt : points) {
        double dx = pt.x - mean.x;
        double dy = pt.y - mean.y;
        max_dist = std::max(max_dist, sqrt(dx * dx + dy * dy));
    }
    if (max_dist < 1e-6) {
        return cv::RotatedRect();
    }

    // �����һ����ĳ���������
    Eigen::Matrix<double, Eigen::Dynamic, 6> A(n, 6);
    for (int i = 0; i < n; ++i) {
        double x = (points[i].x - mean.x) / max_dist;
        double y = (points[i].y - mean.y) / max_dist;
        A.row(i) << x * x, x* y, y* y, x, y, 1.0;
    }

    // SVD���
    Eigen::JacobiSVD<Eigen::Matrix<double, Eigen::Dynamic, 6>> svd(A, Eigen::ComputeFullV);
    Eigen::Matrix<double, 6, 1>eigen_vec = svd.matrixV().col(5);

    double A_coeff = eigen_vec(0);
    double B_coeff = eigen_vec(1);
    double C_coeff = eigen_vec(2);
    double D_coeff = eigen_vec(3);
    double E_coeff = eigen_vec(4);
    double F_coeff = eigen_vec(5);

    // ��ԲԼ��У��
    double discriminant = B_coeff * B_coeff - 4 * A_coeff * C_coeff;
    if (discriminant >= 0) {
        return cv::RotatedRect();
    }

    if (A_coeff * C_coeff < 0) {
        A_coeff = -A_coeff;
        B_coeff = -B_coeff;
        C_coeff = -C_coeff;
        D_coeff = -D_coeff;
        E_coeff = -E_coeff;
        F_coeff = -F_coeff;
    }

    // ������Բ����
    double denom = B_coeff * B_coeff - 4 * A_coeff * C_coeff;
    double cx_norm = (2 * C_coeff * D_coeff - B_coeff * E_coeff) / denom;
    double cy_norm = (2 * A_coeff * E_coeff - B_coeff * D_coeff) / denom;

    double cx = cx_norm * max_dist + mean.x;
    double cy = cy_norm * max_dist + mean.y;
    cv::Point2f center(cx, cy);

    // ������ת��
    double theta_rad = 0.5 * atan2(B_coeff, A_coeff - C_coeff);
    if (theta_rad < 0) theta_rad += CV_PI;

    // �����᳤
    double x = cx_norm, y = cy_norm;
    double K = A_coeff * x * x + B_coeff * x * y + C_coeff * y * y +
        D_coeff * x + E_coeff * y + F_coeff;

    double cos_theta = cos(theta_rad);
    double sin_theta = sin(theta_rad);
    double term1 = A_coeff * cos_theta * cos_theta + B_coeff * cos_theta * sin_theta +
        C_coeff * sin_theta * sin_theta;
    double term2 = A_coeff * sin_theta * sin_theta - B_coeff * cos_theta * sin_theta +
        C_coeff * cos_theta * cos_theta;

    double a_norm = sqrt(fabs(K / term1));
    double b_norm = sqrt(fabs(K / term2));

    double a, b;
    if (a_norm > b_norm) {
        a = a_norm * max_dist;
        b = b_norm * max_dist;
    }
    else {
        a = b_norm * max_dist;
        b = a_norm * max_dist;
        theta_rad += CV_PI / 2;
    }
    theta_rad = fmod(theta_rad, CV_PI);
    double theta_deg = theta_rad * 180.0 / CV_PI;

    if (a < 1e-3 || b < 1e-3) {
        return cv::RotatedRect();
    }

    fit_success = true;
    return cv::RotatedRect(center, cv::Size2f(2 * a, 2 * b), theta_deg);
}

cv::RotatedRect CircleMarkerDetector::fitEllipseFromContour(const std::vector<cv::Point>& contour,
    bool& fit_success) {
    fit_success = false;
    int n = contour.size();
    if (n < params_.min_contour_points) return cv::RotatedRect();

    // �Ⱦ����10������г������
    std::vector<cv::Point> sample_points;
    for (int i = 0; i < 10; ++i) {
        int idx = static_cast<int>((i * (n - 1)) / 10.0);
        sample_points.push_back(contour[idx]);
    }

    cv::RotatedRect ellipse = fitEllipseFromNPoints(sample_points, fit_success);
    if (!fit_success || ellipse.size.width <= 0 || ellipse.size.height <= 0) {
        return ellipse;
    }

    // ����ƽ����������������
    double total_dist_sq = 0.0;
    double max_dist_error = 0.0;
    for (const auto& pt : contour) {
        double dist = pointToEllipseDistance(pt, ellipse);
        total_dist_sq += dist * dist;
        if (dist > max_dist_error) {
            max_dist_error = dist;
        }
    }
    double avg_dist_sq = total_dist_sq / n;

    const double max_allowed_dist = 2.0 * params_.fit_error_thresh;
    if (avg_dist_sq > params_.fit_error_thresh * params_.fit_error_thresh ||
        max_dist_error > max_allowed_dist) {
        fit_success = false;
        return ellipse;
    }

    // ȫ�����
    ellipse = fitEllipseFromNPoints(contour, fit_success);
    if (!fit_success || ellipse.size.width <= 0 || ellipse.size.height <= 0) {
        return ellipse;
    }

    // �ٴ�У��
    max_dist_error = 0.0;
    for (const auto& pt : contour) {
        double dist = pointToEllipseDistance(pt, ellipse);
        if (dist > max_dist_error) {
            max_dist_error = dist;
        }
    }
    if (max_dist_error > max_allowed_dist) {
        fit_success = false;
        return ellipse;
    }

    fit_success = true;
    return ellipse;
}

bool CircleMarkerDetector::isCodingDot(const cv::RotatedRect& ellipse) {
    if (gray_image_.empty()) return true;

    const int sample_points = 100;
    cv::Point2f center = ellipse.center;
    float a = ellipse.size.width / 2.0f;
    float b = ellipse.size.height / 2.0f;
    float angle = ellipse.angle * CV_PI / 180.0f;

    int inside_count = 0;
    int outside_count = 0;
    double inside_brightness_sum = 0.0;
    double outside_brightness_sum = 0.0;

    float inner_radius_factor = 0.8f;
    float outer_radius_factor = 1.1f;

    for (int i = 0; i < sample_points; ++i) {
        float theta = 2 * CV_PI * i / sample_points;

        // ��Բ�ڵ�
        float x_in = inner_radius_factor * a * cos(theta);
        float y_in = inner_radius_factor * b * sin(theta);
        float x_in_rot = x_in * cos(angle) - y_in * sin(angle);
        float y_in_rot = x_in * sin(angle) + y_in * cos(angle);
        int px_in = static_cast<int>(center.x + x_in_rot);
        int py_in = static_cast<int>(center.y + y_in_rot);
        if (px_in >= 0 && px_in < gray_image_.cols && py_in >= 0 && py_in < gray_image_.rows) {
            inside_brightness_sum += gray_image_.at<uchar>(py_in, px_in);
            inside_count++;
        }

        // ��Բ�⻷����
        float x_out = outer_radius_factor * a * cos(theta);
        float y_out = outer_radius_factor * b * sin(theta);
        float x_out_rot = x_out * cos(angle) - y_out * sin(angle);
        float y_out_rot = x_out * sin(angle) + y_out * cos(angle);
        int px_out = static_cast<int>(center.x + x_out_rot);
        int py_out = static_cast<int>(center.y + y_out_rot);
        if (px_out >= 0 && px_out < gray_image_.cols && py_out >= 0 && py_out < gray_image_.rows) {
            outside_brightness_sum += gray_image_.at<uchar>(py_out, px_out);
            outside_count++;
        }
    }

    if (inside_count == 0 || outside_count == 0) return false;

    double avg_in = inside_brightness_sum / inside_count;
    double avg_out = outside_brightness_sum / outside_count;

    return (avg_in - avg_out) > params_.brightness_diff_thresh;
}

bool CircleMarkerDetector::validateEllipse(const cv::RotatedRect& ellipse, double fit_error) {
    float major_axis = std::max(ellipse.size.width, ellipse.size.height);
    float minor_axis = std::min(ellipse.size.width, ellipse.size.height);

    if (major_axis < params_.min_axis_length || major_axis > params_.max_axis_length) {
        return false;
    }

    float axis_ratio = minor_axis / major_axis;
    if (axis_ratio < params_.min_axis_ratio) {
        return false;
    }

    if (fit_error > params_.fit_error_thresh) {
        return false;
    }

    return true;
}

std::vector<CirclePose> CircleMarkerDetector::solvePoseFromEllipse(const cv::RotatedRect& ellipse,
    double radius) {
    std::vector<CirclePose> solutions;

    // 1. ��������ƽ����Բ���� Q_pixel
    double a = ellipse.size.width / 2.0;
    double b = ellipse.size.height / 2.0;
    double cx = ellipse.center.x;
    double cy = ellipse.center.y;
    double theta_rad = ellipse.angle * CV_PI / 180.0;

    cv::Mat R_2d = (cv::Mat_<double>(2, 2) <<
        cos(theta_rad), -sin(theta_rad),
        sin(theta_rad), cos(theta_rad));

    cv::Mat Lambda = (cv::Mat_<double>(2, 2) <<
        1.0 / (a * a), 0,
        0, 1.0 / (b * b));

    cv::Mat A = R_2d * Lambda * R_2d.t();

    cv::Mat center_vec = (cv::Mat_<double>(2, 1) << cx, cy);
    cv::Mat DE = -A * center_vec;
    cv::Mat term_F = center_vec.t() * A * center_vec - 1.0;

    cv::Mat Q_pixel = cv::Mat::zeros(3, 3, CV_64F);
    A.copyTo(Q_pixel(cv::Rect(0, 0, 2, 2)));
    DE.copyTo(Q_pixel(cv::Rect(2, 0, 1, 2)));
    cv::Mat DE_t = DE.t();
    DE_t.copyTo(Q_pixel(cv::Rect(0, 2, 2, 1)));
    Q_pixel.at<double>(2, 2) = term_F.at<double>(0, 0);

    // 2. ת������һ������ϵ
    cv::Mat Q_bar_cv = K_.t() * Q_pixel * K_;

    Eigen::Matrix3d Q_bar;
    cv::cv2eigen(Q_bar_cv, Q_bar);

    // 3. ����ֵ�ֽ�
    Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> eigensolver(Q_bar);
    if (eigensolver.info() != Eigen::Success) return solutions;

    Eigen::Vector3d eval = eigensolver.eigenvalues();
    Eigen::Matrix3d evec = eigensolver.eigenvectors();

    // ����������
    std::vector<int> idx = { 0, 1, 2 };
    std::sort(idx.begin(), idx.end(), [&](int i, int j) {
        return eval(i) > eval(j);
        });

    double l1 = eval(idx[0]);
    double l2 = eval(idx[1]);
    double l3 = eval(idx[2]);

    Eigen::Vector3d v1 = evec.col(idx[0]);
    Eigen::Vector3d v3 = evec.col(idx[2]);

    // ȷ������ֵ���ŷ�����Բ׶����
    if (l1 > 0 && l3 > 0) {
        return solutions;
    }
    if (l1 < 0 && l2 < 0 && l3 > 0) {
        l1 = -l1; l2 = -l2; l3 = -l3;
    }

    // 4. �����⹫ʽ
    double b_term1_sq = (l3 * (l1 - l2)) / (l1 * (l1 - l3));
    double b_term2_sq = (l1 * (l3 - l2)) / (l3 * (l3 - l1));
    double n_term1_sq = (l1 - l2) / (l1 - l3);
    double n_term2_sq = (l3 - l2) / (l3 - l1);

    double b_coeff1 = sqrt(std::abs(b_term1_sq));
    double b_coeff2 = sqrt(std::abs(b_term2_sq));
    double n_coeff1 = sqrt(std::abs(n_term1_sq));
    double n_coeff2 = sqrt(std::abs(n_term2_sq));

    double omegas[4][2] = { {1,1}, {1,-1}, {-1,1}, {-1,-1} };

    for (int i = 0; i < 4; i++) {
        double w1 = omegas[i][0];
        double w2 = omegas[i][1];

        Eigen::Vector3d b_vec = -w1 * radius * b_coeff1 * v1 + w2 * radius * b_coeff2 * v3;

        Eigen::Vector3d n_vec = w1 * n_coeff1 * v1 + w2 * n_coeff2 * v3;

        // ɸѡ��Բ�ı��������ǰ�� (Z > 0)
        if (b_vec.z() <= 0) continue;

        n_vec.normalize();

        // ��������������
        if (n_vec.dot(b_vec) > 0) {
            n_vec = -n_vec;
        }

        // ����λ��
        CirclePose pose;
        pose.position = b_vec.cast<float>();
        pose.normal = n_vec.cast<float>();

        // ������ת����
        Eigen::Vector3d z_axis = n_vec;
        Eigen::Vector3d x_axis = Eigen::Vector3d(1, 0, 0).cross(z_axis);
        if (x_axis.norm() < 1e-3) x_axis = Eigen::Vector3d(0, 1, 0).cross(z_axis);
        x_axis.normalize();
        Eigen::Vector3d y_axis = z_axis.cross(x_axis);

        Eigen::Matrix3d R;
        R.col(0) = x_axis;
        R.col(1) = y_axis;
        R.col(2) = z_axis;
        pose.rotation = R.cast<float>();

        solutions.push_back(pose);
    }

    return solutions;
}

double CircleMarkerDetector::calcReprojectionError(const CirclePose& pose,
    const cv::RotatedRect& ellipse,
    double radius) {
    Eigen::Vector3d pos = pose.position.cast<double>();
    Eigen::Vector3d norm = pose.normal.cast<double>();

    // ����Բƽ������ϵ
    Eigen::Vector3d z_axis = norm.normalized();
    Eigen::Vector3d x_axis = Eigen::Vector3d(1, 0, 0).cross(z_axis);
    if (x_axis.norm() < 1e-3) x_axis = Eigen::Vector3d(0, 1, 0).cross(z_axis);
    x_axis.normalize();
    Eigen::Vector3d y_axis = z_axis.cross(x_axis);

    double fx = K_.at<double>(0, 0);
    double fy = K_.at<double>(1, 1);
    double cx = K_.at<double>(0, 2);
    double cy = K_.at<double>(1, 2);

    // ����Բ�ܵ㲢ͶӰ
    std::vector<cv::Point2f> projected_points;
    int num_samples = 36;
    for (int i = 0; i < num_samples; ++i) {
        double theta = 2.0 * CV_PI * i / num_samples;
        Eigen::Vector3d p_local = radius * (cos(theta) * x_axis + sin(theta) * y_axis);
        Eigen::Vector3d p_world = pos + p_local;

        if (p_world.z() <= 0) continue;

        double u = fx * (p_world.x() / p_world.z()) + cx;
        double v = fy * (p_world.y() / p_world.z()) + cy;
        projected_points.push_back(cv::Point2f((float)u, (float)v));
    }

    if (projected_points.size() < 5) return 1e10;

    // ����ͶӰ�㵽�����Բ��ƽ������
    double total_error = 0.0;
    for (const auto& pt : projected_points) {
        cv::Point pt_int((int)pt.x, (int)pt.y);
        double dist = pointToEllipseDistance(pt_int, ellipse);
        total_error += dist;
    }

    return total_error / projected_points.size();
}

int CircleMarkerDetector::selectBestPose(const std::vector<CirclePose>& poses,
    const cv::RotatedRect& ellipse) {
    if (poses.empty()) return -1;
    if (poses.size() == 1) return 0;

    int best_idx = 0;
    double min_error = 1e10;

    for (size_t i = 0; i < poses.size(); ++i) {
        double error = calcReprojectionError(poses[i], ellipse, params_.marker_radius);
        if (error < min_error) {
            min_error = error;
            best_idx = (int)i;
        }
    }

    return best_idx;
}

std::vector<CirclePose> CircleMarkerDetector::estimatePose(const cv::RotatedRect& ellipse,
    double radius) {
    return solvePoseFromEllipse(ellipse, radius);
}

// std::vector<DetectedMarker> CircleMarkerDetector::detect(const cv::Mat& image) {
//     std::vector<DetectedMarker> markers;

//     // Ԥ����

//     if (image.channels() == 3) {
//         cv::cvtColor(image, gray_image_, cv::COLOR_BGR2GRAY);
//     } else {
//         gray_image_ = image;  // 不clone，直接引用
//     }

//     cv::Mat preprocessed = preprocessImage(image);

//     // ����Ҷ�ͼ���ڱ�����б�
//     if (image.channels() == 3) {
//         cv::cvtColor(image, gray_image_, cv::COLOR_BGR2GRAY);
//     }
//     else {
//         gray_image_ = image.clone();
//     }

//     // ��Ե���
//     cv::Mat edges = extractEdges(preprocessed);

//     // ������ȡ
//     std::vector<std::vector<cv::Point>> contours;
//     std::vector<cv::Vec4i> hierarchy;
//     cv::findContours(edges, contours, hierarchy, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);

//     int marker_id = 0;
//     for (const auto& contour : contours) {
//         if ((int)contour.size() < params_.min_contour_points) continue;

//         bool fit_success = false;
//         cv::RotatedRect ellipse = fitEllipseFromContour(contour, fit_success);
//         if (!fit_success) continue;

//         // ����������
//         double fit_error = calcEllipseFitError(contour, ellipse);

//         // ��֤��Բ
//         if (!validateEllipse(ellipse, fit_error)) continue;

//         // ������б�(��ѡ)
//         if (params_.check_coding_dot && !isCodingDot(ellipse)) continue;

//         // ������־��
//         DetectedMarker marker;
//         marker.id = marker_id++;
//         marker.ellipse = ellipse;
//         marker.center = ellipse.center;
//         marker.major_axis = std::max(ellipse.size.width, ellipse.size.height);
//         marker.minor_axis = std::min(ellipse.size.width, ellipse.size.height);
//         marker.axis_ratio = marker.minor_axis / marker.major_axis;
//         marker.fit_error = fit_error;
//         marker.is_valid = true;

//         markers.push_back(marker);
//     }

//     return markers;
// }


std::vector<DetectedMarker> CircleMarkerDetector::detect(const cv::Mat& image) {
    std::vector<DetectedMarker> markers;

    using Clock = std::chrono::high_resolution_clock;
    using Us    = std::chrono::microseconds;
    auto elapsed = [](auto t0) {
        return std::chrono::duration_cast<Us>(Clock::now() - t0).count();
    };

    // =========================================
    // 1. 预处理
    // =========================================
    auto t0 = Clock::now();
    if (image.channels() == 3) {
        cv::cvtColor(image, gray_image_, cv::COLOR_BGR2GRAY);
    } else {
        gray_image_ = image;  // 不clone，直接引用
    }
    cv::Mat preprocessed = preprocessImage(gray_image_);
    long us_preprocess = elapsed(t0);

    // =========================================
    // 2. 灰度图转换
    // =========================================
    t0 = Clock::now();
    // if (image.channels() == 3)
    //     cv::cvtColor(image, gray_image_, cv::COLOR_BGR2GRAY);
    // else
    //     gray_image_ = image;
    long us_gray = elapsed(t0);

    // =========================================
    // 3. Canny 边缘检测
    // =========================================
    t0 = Clock::now();
    cv::Mat edges = extractEdges(preprocessed);
    long us_canny = elapsed(t0);

    // =========================================
    // 4. 轮廓提取
    // =========================================
    t0 = Clock::now();
    std::vector<std::vector<cv::Point>> contours;
    std::vector<cv::Vec4i> hierarchy;
    cv::findContours(edges, contours, hierarchy,
                     cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);
    long us_find_contours = elapsed(t0);

    // =========================================
    // 5. 椭圆拟合循环（逐个统计）
    // =========================================
    long us_fit_total      = 0;  // fitEllipseFromContour 累计
    long us_error_total    = 0;  // calcEllipseFitError 累计
    long us_validate_total = 0;  // validateEllipse 累计
    long us_coding_total   = 0;  // isCodingDot 累计

    int cnt_contour_total  = 0;  // 参与处理的轮廓数
    int cnt_fit_pass       = 0;  // 拟合成功数
    int cnt_validate_pass  = 0;  // 验证通过数
    int cnt_coding_pass    = 0;  // 编码点检测通过数

    auto t_loop = Clock::now();

    int marker_id = 0;
    for (const auto& contour : contours) {
        if ((int)contour.size() < params_.min_contour_points) continue;
        cnt_contour_total++;

        // ---- fitEllipseFromContour ----
        t0 = Clock::now();
        bool fit_success = false;
        cv::RotatedRect ellipse = fitEllipseFromContour(contour, fit_success);
        us_fit_total += elapsed(t0);
        if (!fit_success) continue;
        cnt_fit_pass++;

        // ---- calcEllipseFitError ----
        t0 = Clock::now();
        double fit_error = calcEllipseFitError(contour, ellipse);
        us_error_total += elapsed(t0);

        // ---- validateEllipse ----
        t0 = Clock::now();
        bool valid = validateEllipse(ellipse, fit_error);
        us_validate_total += elapsed(t0);
        if (!valid) continue;
        cnt_validate_pass++;

        // ---- isCodingDot（可选）----
        if (params_.check_coding_dot) {
            t0 = Clock::now();
            bool is_coding = isCodingDot(ellipse);
            us_coding_total += elapsed(t0);
            if (!is_coding) continue;
            cnt_coding_pass++;
        }

        // ---- 构建 marker ----
        DetectedMarker marker;
        marker.id         = marker_id++;
        marker.ellipse    = ellipse;
        marker.center     = ellipse.center;
        marker.major_axis = std::max(ellipse.size.width, ellipse.size.height);
        marker.minor_axis = std::min(ellipse.size.width, ellipse.size.height);
        marker.axis_ratio = marker.minor_axis / marker.major_axis;
        marker.fit_error  = fit_error;
        marker.is_valid   = true;
        markers.push_back(marker);
    }

    long us_loop_total = elapsed(t_loop);

    // =========================================
    // 打印详细报告
    // =========================================
    long us_total = us_preprocess + us_gray + us_canny
                  + us_find_contours + us_loop_total;

    // // 计算各阶段占比
    // auto pct = [&](long us) -> float {
    //     return (us_total > 0) ? (100.0f * us / us_total) : 0.0f;
    // };

    // printf("\n");
    // printf("┌─────────────────────────────────────────────────────────┐\n");
    // printf("│                  detect() 耗时分析报告                   │\n");
    // printf("├─────────────────────────────────────────────────────────┤\n");
    // printf("│  图像尺寸    : %d x %d                                   \n",
    //        image.cols, image.rows);
    // printf("│  轮廓总数    : %-5zu  参与拟合: %-5d                     \n",
    //        contours.size(), cnt_contour_total);
    // printf("│  拟合成功    : %-5d  验证通过: %-5d  最终标记: %-5d     \n",
    //        cnt_fit_pass, cnt_validate_pass, (int)markers.size());
    // printf("├──────────────────┬────────────┬──────────┬──────────────┤\n");
    // printf("│  阶段            │  耗时(us)  │  耗时ms  │  占比        │\n");
    // printf("├──────────────────┼────────────┼──────────┼──────────────┤\n");
    // printf("│  预处理(高斯等)  │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_preprocess,    us_preprocess    / 1000.0f, pct(us_preprocess));
    // printf("│  灰度转换        │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_gray,          us_gray          / 1000.0f, pct(us_gray));
    // printf("│  Canny边缘       │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_canny,         us_canny         / 1000.0f, pct(us_canny));
    // printf("│  findContours    │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_find_contours, us_find_contours / 1000.0f, pct(us_find_contours));
    // printf("├──────────────────┼────────────┼──────────┼──────────────┤\n");
    // printf("│  椭圆循环(合计)  │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_loop_total,    us_loop_total    / 1000.0f, pct(us_loop_total));
    // printf("│  ├ fitEllipse    │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_fit_total,     us_fit_total     / 1000.0f, pct(us_fit_total));
    // printf("│  ├ calcFitError  │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_error_total,   us_error_total   / 1000.0f, pct(us_error_total));
    // printf("│  ├ validateEllip │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_validate_total,us_validate_total/ 1000.0f, pct(us_validate_total));
    // if (params_.check_coding_dot) {
    // printf("│  └ isCodingDot   │ %8ld   │ %6.2f   │  %5.1f %%    │\n",
    //        us_coding_total,  us_coding_total  / 1000.0f, pct(us_coding_total));
    // }
    // printf("├──────────────────┼────────────┼──────────┼──────────────┤\n");
    // printf("│  ★ detect总耗时  │ %8ld   │ %6.2f   │  100.0 %%    │\n",
    //        us_total,         us_total         / 1000.0f);
    // printf("│  ★ 理论最大帧率  │            │          │  %6.1f fps  │\n",
    //        1000000.0f / us_total);
    // printf("└──────────────────┴────────────┴──────────┴──────────────┘");
    // printf("");

    return markers;
}



std::vector<DetectedMarker> CircleMarkerDetector::detectAndEstimatePose(const cv::Mat& image) {
    // �ȼ����Բ
    std::vector<DetectedMarker> markers = detect(image);

    // ��ÿ����־�����λ��
    for (auto& marker : markers) {
        if (!marker.is_valid) continue;

        marker.poses = solvePoseFromEllipse(marker.ellipse, params_.marker_radius);

        // ����ÿ�������ͶӰ���
        for (auto& pose : marker.poses) {
            pose.reprojection_error = calcReprojectionError(pose, marker.ellipse,
                params_.marker_radius);
        }

        // ѡ�����λ��
        marker.best_pose_idx = selectBestPose(marker.poses, marker.ellipse);
    }

    return markers;
}

cv::Mat CircleMarkerDetector::drawResults(const cv::Mat& image,
    const std::vector<DetectedMarker>& markers,
    bool draw_pose) {
    cv::Mat result;
    if (image.channels() == 1) {
        cv::cvtColor(image, result, cv::COLOR_GRAY2BGR);
    }
    else {
        result = image.clone();
    }

    double fx = K_.at<double>(0, 0);
    double fy = K_.at<double>(1, 1);
    double cx = K_.at<double>(0, 2);
    double cy = K_.at<double>(1, 2);

    for (const auto& marker : markers) {
        if (!marker.is_valid) continue;

        // ������Բ
        cv::ellipse(result, marker.ellipse, cv::Scalar(0, 255, 0), 2);

        // �������ĵ�
        cv::circle(result, marker.center, 4, cv::Scalar(255, 0, 0), -1);

        // ����ID
        std::string id_text = "ID:" + std::to_string(marker.id);
        cv::putText(result, id_text,
            cv::Point((int)marker.center.x + 10, (int)marker.center.y - 10),
            cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 255), 1);

        // ����λ����Ϣ
        if (draw_pose && marker.best_pose_idx >= 0 &&
            marker.best_pose_idx < (int)marker.poses.size()) {

            const CirclePose& pose = marker.poses[marker.best_pose_idx];
            Eigen::Vector3d pos = pose.position.cast<double>();
            Eigen::Vector3d norm = pose.normal.cast<double>();

            // ���Ʒ�������ͷ
            double arrow_length = params_.marker_radius * 2;
            Eigen::Vector3d arrow_end = pos + norm * arrow_length;

            if (pos.z() > 0 && arrow_end.z() > 0) {
                int u1 = (int)(fx * pos.x() / pos.z() + cx);
                int v1 = (int)(fy * pos.y() / pos.z() + cy);
                int u2 = (int)(fx * arrow_end.x() / arrow_end.z() + cx);
                int v2 = (int)(fy * arrow_end.y() / arrow_end.z() + cy);

                cv::arrowedLine(result, cv::Point(u1, v1), cv::Point(u2, v2),
                    cv::Scalar(0, 0, 255), 2, cv::LINE_AA, 0, 0.3);
            }

            // ��ʾλ����Ϣ
            char pos_text[100];
            snprintf(pos_text, sizeof(pos_text), "Z:%.3fm", pos.z());
            cv::putText(result, pos_text,
                cv::Point((int)marker.center.x + 10, (int)marker.center.y + 15),
                cv::FONT_HERSHEY_SIMPLEX, 0.4, cv::Scalar(255, 255, 0), 1);
        }
    }

    // ����ͳ����Ϣ
    std::string count_text = "Markers: " + std::to_string(markers.size());
    cv::putText(result, count_text, cv::Point(20, 30),
        cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 255, 0), 2);

    return result;
}

void CircleMarkerDetector::saveResults(const std::vector<DetectedMarker>& markers,
    const std::string& output_path,
    bool save_pose) {
    std::ofstream ofs(output_path);
    if (!ofs.is_open()) {
        std::cerr << "�޷�������ļ�: " << output_path << std::endl;
        return;
    }

    // д��ͷ��
    ofs << "# Circle Marker Detection Results\n";
    ofs << "# Total markers: " << markers.size() << std::endl;
        if (save_pose) {
            ofs << "# Format: ID, CenterX, CenterY, MajorAxis, MinorAxis, Angle, "
                << "PosX, PosY, PosZ, NormalX, NormalY, NormalZ, ReprojError" << std::endl;
        }
        else {
            ofs << "# Format: ID, CenterX, CenterY, MajorAxis, MinorAxis, Angle, FitError" << std::endl;
        }

    for (const auto& marker : markers) {
        if (!marker.is_valid) continue;

        ofs << marker.id << ", "
            << marker.center.x << ", " << marker.center.y << ", "
            << marker.major_axis << ", " << marker.minor_axis << ", "
            << marker.ellipse.angle;

        if (save_pose && marker.best_pose_idx >= 0 &&
            marker.best_pose_idx < (int)marker.poses.size()) {
            const CirclePose& pose = marker.poses[marker.best_pose_idx];
            ofs << ", " << pose.position.x() << ", " << pose.position.y() << ", "
                << pose.position.z()
                << ", " << pose.normal.x() << ", " << pose.normal.y() << ", "
                << pose.normal.z()
                << ", " << pose.reprojection_error;
        }
        else {
            ofs << ", " << marker.fit_error;
        }

        ofs <<" "<< std::endl;
    }

    ofs.close();
    std::cout << "����ѱ�����: " << output_path << std::endl;
}

void CircleMarkerDetector::batchProcess(const std::string& folder_path,
    const std::string& output_folder) {
    std::vector<std::string> supported_exts = { ".png", ".jpg", ".jpeg", ".tif", ".tiff", ".bmp" };

    if (!std::filesystem::exists(folder_path)) {
        std::cerr << "�ļ��в�����: " << folder_path << std::endl;
        return;
    }

    // ��������ļ���
    std::filesystem::path base_path = std::filesystem::path(folder_path);
    std::filesystem::path img_output_folder, txt_output_folder;

    if (output_folder.empty()) {
        img_output_folder = base_path / "DetectedImages";
        txt_output_folder = base_path / "DetectionResults";
    }
    else {
        img_output_folder = std::filesystem::path(output_folder) / "DetectedImages";
        txt_output_folder = std::filesystem::path(output_folder) / "DetectionResults";
    }

    if (!std::filesystem::exists(img_output_folder))
        std::filesystem::create_directories(img_output_folder);
    if (!std::filesystem::exists(txt_output_folder))
        std::filesystem::create_directories(txt_output_folder);

    int count = 0;
    int total_markers = 0;

    for (const auto& entry : std::filesystem::directory_iterator(folder_path)) {
        if (!entry.is_regular_file()) continue;

        std::string ext = entry.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        if (std::find(supported_exts.begin(), supported_exts.end(), ext) == supported_exts.end())
            continue;

        std::string filename = entry.path().filename().string();
        std::string stem = entry.path().stem().string();

        std::cout << "���� [" << ++count << "]: " << filename << std::endl;

        // ��ȡͼ��
        cv::Mat image = cv::imread(entry.path().string());
        if (image.empty()) {
            std::cerr << "  �޷���ȡͼ������" << std::endl;
            continue;
        }

        // ��Ⲣ����λ��
        std::vector<DetectedMarker> markers = detectAndEstimatePose(image);
        total_markers += markers.size();

        std::cout << "  ��⵽ " << markers.size() << " ����־��" << std::endl;

        // ���ƽ��
        cv::Mat result_img = drawResults(image, markers, true);

        // ������ͼ��
        std::string img_save_path = (img_output_folder / (stem + "_detected.png")).string();
        cv::imwrite(img_save_path, result_img);

        // �������ı�
        std::string txt_save_path = (txt_output_folder / (stem + ".txt")).string();
        saveResults(markers, txt_save_path, true);
    }

    std::cout << "\n========================================" << std::endl;
    std::cout << "�����������!" << std::endl;
    std::cout << "����ͼ����: " << count << std::endl;
    std::cout << "����־������: " << total_markers << std::endl;
    std::cout << "���ͼ�񱣴���: " << img_output_folder << std::endl;
    std::cout << "����ı�������: " << txt_output_folder << std::endl;
    std::cout << "========================================" << std::endl;
}
