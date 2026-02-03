#include <opencv2/opencv.hpp>
#include <string>
#include <vector>
#include "camera_calibrator.h"

int main() {
    // 1. 初始化标定器（棋盘格9x6内角点，单格25mm）
    CameraCalibrator calibrator(cv::Size(8, 11), 0.015f);

    // 2. 添加标定图像（替换为你的图像路径列表）
    // calibrator.loadImagePaths("/home/sq/code/UnderwaterCalibration/image/data20241219/L/CbtOne");
    // calibrator.loadImagePaths("/home/sq/code/UnderwaterCalibration/image/ZED/left");
    calibrator.loadImagePaths("/home/firefly/Desktop/code/VideoDistanceDetection/image/calib_image");
    calibrator.loadImages();

    // 3. 执行标定
    if (calibrator.calibrate()) {
        // 4. 保存标定结果
        calibrator.saveCalibration("camera_params.yml");
    }

    cv::destroyAllWindows();
    return 0;
}