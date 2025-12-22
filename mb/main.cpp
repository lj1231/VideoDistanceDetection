/**
 * @file main.cpp
 * @brief 圆形标志点检测与位姿估计示例程序
 */
#include "CircleDetector.h"

int main(int argc, char** argv) {
    std::cout << "============================================" << std::endl;
    std::cout << "   圆形标志点检测与位姿估计系统" << std::endl;
    std::cout << "============================================\n" << std::endl;

    // 1. 设置相机内参
    cv::Mat K = (cv::Mat_<double>(3, 3) <<
        1000.0, 0, 960.0,
        0, 1000.0, 540.0,
        0, 0, 1.0);

    // 2. 配置检测参数
    DetectorParams params;
    params.min_axis_length = 40.0;          // 最小轴长5像素
    params.max_axis_length = 100.0;        // 最大轴长500像素
    params.min_axis_ratio = 0.3;           // 最小轴比0.3
    params.fit_error_thresh = 2.0;         // 拟合误差阈值2像素
    params.min_contour_points = 20;        // 最小轮廓点数
    params.marker_radius = 0.025;          // 标志点实际半径25mm
    params.check_coding_dot = false;       // 不检查编码点特征
    params.canny_low_thresh = 30.0;
    params.canny_high_thresh = 150.0;

    // 3. 创建检测器
    CircleMarkerDetector detector(K, params);
    std::string image_path = "D:/项目文件/广西卡迪亚/图像/_20250804191136_9_400.png";
    std::cout << "处理单张图像: " << image_path << std::endl;

    cv::Mat image = cv::imread(image_path);
    if (image.empty()) {
        std::cerr << "无法读取图像: " << image_path << std::endl;
        return -1;
    }

    // 检测并估计位姿
    std::vector<DetectedMarker> markers = detector.detectAndEstimatePose(image);

    // 输出结果
    std::cout << "\n检测到 " << markers.size() << " 个标志点:\n" << std::endl;

    for (const auto& marker : markers) {
        //二维信息
        std::cout << "--- 标志点 ID: " << marker.id << " ---" << std::endl;
        std::cout << "  椭圆中心: (" << marker.center.x << ", " << marker.center.y << ")" << std::endl;
        std::cout << "  长轴/短轴: " << marker.major_axis << " / " << marker.minor_axis << " 像素" << std::endl;
        std::cout << "  轴比: " << marker.axis_ratio << std::endl;
        std::cout << "  拟合误差: " << marker.fit_error << " 像素" << std::endl;

        //三维信息
        if (marker.best_pose_idx >= 0 && marker.best_pose_idx < (int)marker.poses.size()) {
            const CirclePose& pose = marker.poses[0];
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

    // 绘制并显示结果
    cv::Mat result = detector.drawResults(image, markers, true);

    cv::namedWindow("Detection Result", cv::WINDOW_NORMAL);
    cv::imshow("Detection Result", result);

    // 保存结果
    std::string output_img = "detection_result.png";
    std::string output_txt = "detection_result.txt";
    cv::imwrite(output_img, result);
    detector.saveResults(markers, output_txt, true);

    std::cout << "结果已保存: " << output_img << ", " << output_txt << std::endl;

    cv::waitKey(0);

    return 0;
}


