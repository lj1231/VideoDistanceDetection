#ifndef CIRCLE_MARKER_DETECTOR_H
#define CIRCLE_MARKER_DETECTOR_H

#include <Eigen/Dense>
#include <opencv2/opencv.hpp>
#include <opencv2/core/eigen.hpp>
#include <iostream>
#include <vector>
#include <cmath>
#include <string>
#include <filesystem>
#include <fstream>
#include <algorithm>

/**
    * @brief 圆形标志点的3D位姿结构体
    */
struct CirclePose {
    Eigen::Vector3f position;      // 圆心位置 (X, Y, Z) 相机坐标系
    Eigen::Vector3f normal;        // 圆平面法向量
    Eigen::Matrix3f rotation;      // 旋转矩阵 (圆平面坐标系到相机坐标系)
    double reprojection_error;     // 重投影误差

    CirclePose() : reprojection_error(0.0) {
        position.setZero();
        normal.setZero();
        rotation.setIdentity();
    }
};

/**
    * @brief 检测到的椭圆标志点信息
    */
struct DetectedMarker {
    int id;                                // 标志点ID
    cv::RotatedRect ellipse;               // 检测到的椭圆参数
    cv::Point2f center;                    // 椭圆中心(像素坐标)
    float major_axis;                      // 长轴长度(像素)
    float minor_axis;                      // 短轴长度(像素)
    float axis_ratio;                      // 轴比 (短轴/长轴)
    double fit_error;                      // 椭圆拟合误差
    std::vector<CirclePose> poses;         // 可能的3D位姿解(通常2个)
    int best_pose_idx;                     // 最佳位姿索引
    bool is_valid;                         // 是否有效

    DetectedMarker() : id(-1), major_axis(0), minor_axis(0),
        axis_ratio(0), fit_error(0), best_pose_idx(-1), is_valid(false) {}
};

/**
    * @brief 检测器参数配置
    */
struct DetectorParams {
    // 椭圆检测参数
    double min_axis_length = 5.0;          // 最小轴长(像素)
    double max_axis_length = 500.0;        // 最大轴长(像素)
    double min_axis_ratio = 0.3;           // 最小轴比(用于筛选椭圆)
    double fit_error_thresh = 2.0;         // 拟合误差阈值(像素)
    int min_contour_points = 20;           // 最小轮廓点数

    // Canny边缘检测参数
    double canny_low_thresh = 30.0;
    double canny_high_thresh = 150.0;
    int gaussian_kernel_size = 3;

    // 编码点判别参数
    bool check_coding_dot = false;         // 是否检查编码点特征
    double brightness_diff_thresh = 30.0;  // 亮度差阈值

    // 位姿估计参数
    double marker_radius = 0.05;           // 标志点实际半径(米)
};

/**
    * @brief 圆形标志点检测与位姿估计类
    */
class CircleMarkerDetector {
public:
    /**
        * @brief 构造函数
        * @param camera_matrix 相机内参矩阵 3x3
        * @param params 检测器参数
        */
    CircleMarkerDetector(const cv::Mat& camera_matrix, const DetectorParams& params = DetectorParams());

    /**
        * @brief 析构函数
        */
    ~CircleMarkerDetector() = default;

    /**
        * @brief 设置相机内参
        * @param camera_matrix 3x3相机内参矩阵
        */
    void setCameraMatrix(const cv::Mat& camera_matrix);

    /**
        * @brief 设置检测参数
        * @param params 检测器参数
        */
    void setParams(const DetectorParams& params);

    /**
        * @brief 设置标志点实际半径
        * @param radius 半径(米)
        */
    void setMarkerRadius(double radius);

    /**
        * @brief 检测图像中的所有圆形标志点
        * @param image 输入图像(灰度或彩色)
        * @return 检测到的标志点列表
        */
    std::vector<DetectedMarker> detect(const cv::Mat& image);

    /**
        * @brief 检测并估计位姿
        * @param image 输入图像
        * @return 检测到的标志点列表(包含位姿)
        */
    std::vector<DetectedMarker> detectAndEstimatePose(const cv::Mat& image);

    /**
        * @brief 对单个椭圆估计3D位姿
        * @param ellipse 椭圆参数
        * @param radius 圆的实际半径(米)
        * @return 可能的位姿解列表
        */
    std::vector<CirclePose> estimatePose(const cv::RotatedRect& ellipse, double radius);

    /**
        * @brief 绘制检测结果
        * @param image 输入图像
        * @param markers 检测到的标志点
        * @param draw_pose 是否绘制位姿信息
        * @return 绘制结果的图像
        */
    cv::Mat drawResults(const cv::Mat& image, const std::vector<DetectedMarker>& markers,
        bool draw_pose = true);

    /**
        * @brief 保存检测结果到文件
        * @param markers 检测到的标志点
        * @param output_path 输出文件路径
        * @param save_pose 是否保存位姿信息
        */
    void saveResults(const std::vector<DetectedMarker>& markers,
        const std::string& output_path, bool save_pose = true);

    /**
        * @brief 批量处理文件夹中的图像
        * @param folder_path 文件夹路径
        * @param output_folder 输出文件夹路径(空则在原文件夹下创建)
        */
    void batchProcess(const std::string& folder_path, const std::string& output_folder = "");

private:
    cv::Mat K_;                    // 相机内参矩阵
    DetectorParams params_;        // 检测参数
    cv::Mat gray_image_;           // 当前处理的灰度图像

    /**
        * @brief 预处理图像
        */
    cv::Mat preprocessImage(const cv::Mat& image);

    /**
        * @brief 提取边缘
        */
    cv::Mat extractEdges(const cv::Mat& preprocessed);

    /**
        * @brief 从轮廓拟合椭圆
        */
    cv::RotatedRect fitEllipseFromContour(const std::vector<cv::Point>& contour,
        bool& fit_success);

    /**
        * @brief 使用N个点拟合椭圆(最小二乘法)
        */
    cv::RotatedRect fitEllipseFromNPoints(const std::vector<cv::Point>& points,
        bool& fit_success);

    /**
        * @brief 计算点到椭圆的距离
        */
    double pointToEllipseDistance(const cv::Point& pt, const cv::RotatedRect& ellipse);

    /**
        * @brief 计算椭圆拟合误差
        */
    double calcEllipseFitError(const std::vector<cv::Point>& contour,
        const cv::RotatedRect& ellipse);

    /**
        * @brief 判断是否为编码点(内白外黑)
        */
    bool isCodingDot(const cv::RotatedRect& ellipse);

    /**
        * @brief 验证椭圆有效性
        */
    bool validateEllipse(const cv::RotatedRect& ellipse, double fit_error);

    /**
        * @brief 从椭圆投影恢复圆的3D位姿
        */
    std::vector<CirclePose> solvePoseFromEllipse(const cv::RotatedRect& ellipse, double radius);

    /**
        * @brief 选择最佳位姿解
        */
    int selectBestPose(const std::vector<CirclePose>& poses, const cv::RotatedRect& ellipse);

    /**
        * @brief 计算重投影误差
        */
    double calcReprojectionError(const CirclePose& pose, const cv::RotatedRect& ellipse,
        double radius);
};
#endif