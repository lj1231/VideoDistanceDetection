#ifndef V4L2_CAPTURE_H
#define V4L2_CAPTURE_H

#include <linux/videodev2.h>
#include <cstddef>
#include <errno.h>
#include <string.h>
#include <sys/ioctl.h>

#define MAX_BUFFERS 4

typedef struct {
    int fd;
    int width;
    int height;
    unsigned int pixel_format;
    int buffer_count;
    struct buffer {
        void *start;
        size_t length;
    } buffers[MAX_BUFFERS];
} v4l2_device_t;

/**
 * @brief 初始化V4L2设备
 * @param device_path 设备路径，如 "/dev/video0"
 * @param width 请求的图像宽度
 * @param height 请求的图像高度
 * @param pixel_format 像素格式，如 V4L2_PIX_FMT_MJPEG
 * @return 成功返回设备句柄，失败返回NULL
 */
v4l2_device_t* v4l2_init(const char *device_path, int width, int height, unsigned int pixel_format);

/**
 * @brief 开始采集
 * @param dev 设备句柄
 * @return 成功返回0，失败返回-1
 */
int v4l2_start_capturing(v4l2_device_t *dev);

/**
 * @brief 采集一帧图像
 * @param dev 设备句柄
 * @param data 输出参数，指向图像数据的指针
 * @param size 输出参数，图像数据大小
 * @param timeout_ms 超时时间(毫秒)，-1表示无限等待
 * @return 成功返回0，失败返回-1
 */
int v4l2_capture_frame(v4l2_device_t *dev, void **data, size_t *size, int timeout_ms);

/**
 * @brief 保存当前帧到文件
 * @param dev 设备句柄
 * @param filename 文件名
 * @param timeout_ms 超时时间(毫秒)
 * @return 成功返回保存的字节数，失败返回-1
 */
int v4l2_save_frame(v4l2_device_t *dev, const char *filename, int timeout_ms);


/**
 * @brief 设置相机曝光时间（绝对曝光）
 * @param dev 设备句柄
 * @param exposure 曝光值（单位依设备而定，常见为“绝对曝光”刻度；建议先查询范围）
 * @return 成功返回0，失败返回-1
 */
int v4l2_set_exposure(v4l2_device_t *dev, int exposure);


/**
 * @brief 停止采集
 * @param dev 设备句柄
 * @return 成功返回0，失败返回-1
 */
int v4l2_stop_capturing(v4l2_device_t *dev);

/**
 * @brief 释放设备资源
 * @param dev 设备句柄
 */
void v4l2_cleanup(v4l2_device_t *dev);

/**
 * @brief 获取像素格式名称
 * @param format 像素格式
 * @return 格式名称字符串
 */
const char* v4l2_get_format_name(unsigned int format);

#endif /* V4L2_CAPTURE_H */