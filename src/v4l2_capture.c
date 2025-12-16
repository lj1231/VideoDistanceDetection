#include "v4l2_capture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <errno.h>
#include <poll.h>

static int xioctl(int fd, int request, void *arg) {
    int r;
    do {
        r = ioctl(fd, request, arg);
    } while (r == -1 && errno == EINTR);
    return r;
}

static int query_capability(v4l2_device_t *dev) {
    struct v4l2_capability cap;
    
    if (xioctl(dev->fd, VIDIOC_QUERYCAP, &cap) == -1) {
        perror("VIDIOC_QUERYCAP");
        return -1;
    }
    
    if (!(cap.capabilities & V4L2_CAP_VIDEO_CAPTURE)) {
        fprintf(stderr, "设备不支持视频采集\n");
        return -1;
    }
    
    if (!(cap.capabilities & V4L2_CAP_STREAMING)) {
        fprintf(stderr, "设备不支持流式I/O\n");
        return -1;
    }
    
    printf("设备名称: %s\n", cap.card);
    printf("驱动程序: %s\n", cap.driver);
    printf("总线信息: %s\n", cap.bus_info);
    
    return 0;
}

static int set_format(v4l2_device_t *dev) {
    struct v4l2_format fmt;
    
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    fmt.fmt.pix.width = dev->width;
    fmt.fmt.pix.height = dev->height;
    fmt.fmt.pix.pixelformat = dev->pixel_format;
    fmt.fmt.pix.field = V4L2_FIELD_NONE;
    
    if (xioctl(dev->fd, VIDIOC_S_FMT, &fmt) == -1) {
        perror("VIDIOC_S_FMT");
        return -1;
    }
    
    // 更新实际设置的参数
    dev->width = fmt.fmt.pix.width;
    dev->height = fmt.fmt.pix.height;
    dev->pixel_format = fmt.fmt.pix.pixelformat;
    
    printf("设置格式: %s\n", v4l2_get_format_name(dev->pixel_format));
    printf("设置分辨率: %dx%d\n", dev->width, dev->height);
    printf("行字节数: %d\n", fmt.fmt.pix.bytesperline);
    printf("图像大小: %d\n", fmt.fmt.pix.sizeimage);
    
    return 0;
}

static int request_buffers(v4l2_device_t *dev) {
    struct v4l2_requestbuffers req;
    
    memset(&req, 0, sizeof(req));
    req.count = MAX_BUFFERS;
    req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    req.memory = V4L2_MEMORY_MMAP;
    
    if (xioctl(dev->fd, VIDIOC_REQBUFS, &req) == -1) {
        perror("VIDIOC_REQBUFS");
        return -1;
    }
    
    if (req.count < 2) {
        fprintf(stderr, "缓冲区数量不足: %d\n", req.count);
        return -1;
    }
    
    dev->buffer_count = req.count;
    printf("分配缓冲区数量: %d\n", dev->buffer_count);
    
    return 0;
}

static int map_buffers(v4l2_device_t *dev) {
    for (int i = 0; i < dev->buffer_count; i++) {
        struct v4l2_buffer buf;
        
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        
        if (xioctl(dev->fd, VIDIOC_QUERYBUF, &buf) == -1) {
            perror("VIDIOC_QUERYBUF");
            return -1;
        }
        
        dev->buffers[i].length = buf.length;
        dev->buffers[i].start = mmap(NULL, buf.length,
                                   PROT_READ | PROT_WRITE,
                                   MAP_SHARED,
                                   dev->fd, buf.m.offset);
        
        if (dev->buffers[i].start == MAP_FAILED) {
            perror("mmap");
            return -1;
        }
        
        printf("缓冲区 %d: 地址=%p, 大小=%zu\n", 
               i, dev->buffers[i].start, dev->buffers[i].length);
    }
    return 0;
}

v4l2_device_t* v4l2_init(const char *device_path, int width, int height, unsigned int pixel_format) {
    v4l2_device_t *dev = (v4l2_device_t*)malloc(sizeof(v4l2_device_t));
    if (!dev) {
        perror("malloc");
        return NULL;
    }
    
    memset(dev, 0, sizeof(v4l2_device_t));
    dev->width = width;
    dev->height = height;
    dev->pixel_format = pixel_format;
    
    // 打开设备
    dev->fd = open(device_path, O_RDWR);
    if (dev->fd == -1) {
        perror("open");
        free(dev);
        return NULL;
    }
    
    // 查询设备能力
    if (query_capability(dev) == -1) {
        close(dev->fd);
        free(dev);
        return NULL;
    }
    
    // 设置格式
    if (set_format(dev) == -1) {
        close(dev->fd);
        free(dev);
        return NULL;
    }
    
    // 申请缓冲区
    if (request_buffers(dev) == -1) {
        close(dev->fd);
        free(dev);
        return NULL;
    }
    
    // 内存映射
    if (map_buffers(dev) == -1) {
        close(dev->fd);
        free(dev);
        return NULL;
    }
    
    return dev;
}

int v4l2_start_capturing(v4l2_device_t *dev) {
    // 将所有缓冲区加入队列
    for (int i = 0; i < dev->buffer_count; i++) {
        struct v4l2_buffer buf;
        
        memset(&buf, 0, sizeof(buf));
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index = i;
        
        if (xioctl(dev->fd, VIDIOC_QBUF, &buf) == -1) {
            perror("VIDIOC_QBUF");
            return -1;
        }
    }
    
    // 开始流
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (xioctl(dev->fd, VIDIOC_STREAMON, &type) == -1) {
        perror("VIDIOC_STREAMON");
        return -1;
    }
    
    printf("开始采集视频流\n");
    return 0;
}

int v4l2_capture_frame(v4l2_device_t *dev, void **data, size_t *size, int timeout_ms) {
    struct pollfd pfd;
    pfd.fd = dev->fd;
    pfd.events = POLLIN;
    
    // 等待数据可读
    int ret = poll(&pfd, 1, timeout_ms);
    if (ret == -1) {
        perror("poll");
        return -1;
    } else if (ret == 0) {
        fprintf(stderr, "采集超时\n");
        return -1;
    }
    
    if (!(pfd.revents & POLLIN)) {
        fprintf(stderr, "设备未就绪\n");
        return -1;
    }
    
    // 从队列中取出缓冲区
    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    buf.memory = V4L2_MEMORY_MMAP;
    
    if (xioctl(dev->fd, VIDIOC_DQBUF, &buf) == -1) {
        perror("VIDIOC_DQBUF");
        return -1;
    }
    
    // 返回数据指针和大小
    *data = dev->buffers[buf.index].start;
    *size = buf.bytesused;
    
    // 重新将缓冲区加入队列
    if (xioctl(dev->fd, VIDIOC_QBUF, &buf) == -1) {
        perror("VIDIOC_QBUF");
        return -1;
    }
    
    return 0;
}

int v4l2_save_frame(v4l2_device_t *dev, const char *filename, int timeout_ms) {
    void *data;
    size_t size;
    
    if (v4l2_capture_frame(dev, &data, &size, timeout_ms) == -1) {
        return -1;
    }
    
    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        perror("fopen");
        return -1;
    }
    
    size_t written = fwrite(data, 1, size, fp);
    fclose(fp);
    
    if (written != size) {
        fprintf(stderr, "写入文件不完整: %zu/%zu\n", written, size);
        return -1;
    }
    
    printf("保存图像: %s, 大小: %zu 字节\n", filename, size);
    return (int)size;
}


int v4l2_set_exposure(v4l2_device_t *dev, int exposure)
{
    // Camera Controls
    //                   auto_exposure 0x009a0901 (menu)   : min=0 max=3 default=3 value=1
    //          exposure_time_absolute 0x009a0902 (int)    : min=1 max=10000 step=1 default=312 value=500

    if (!dev) {
        errno = EINVAL;
        return -1;
    }

    // 假设 dev 内部保存了打开的设备 fd；按你的实际字段名改这里
    int fd = dev->fd;
    if (fd < 0) {
        errno = EBADF;
        return -1;
    }

    if(exposure<1||exposure>10000){
        printf("曝光数值范围 min=1 max=10000\n");
        return -1;
    }

    // 1) 先切到手动曝光（很多 UVC 设备需要这样才能设置曝光值）
    struct v4l2_control ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.id = V4L2_CID_EXPOSURE_AUTO;
    ctrl.value = V4L2_EXPOSURE_MANUAL; // 手动曝光
    if (ioctl(fd, VIDIOC_S_CTRL, &ctrl) < 0) {
        // 不支持该控制项时，可能会返回 EINVAL；是否忽略取决于你的需求
        return -1;
    }

    // 2) 设置曝光时间/曝光值
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.id = V4L2_CID_EXPOSURE_ABSOLUTE;
    ctrl.value = exposure;

    if (ioctl(fd, VIDIOC_S_CTRL, &ctrl) < 0) {
        return -1;
    }

    return 0;
}

int v4l2_stop_capturing(v4l2_device_t *dev) {
    enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (xioctl(dev->fd, VIDIOC_STREAMOFF, &type) == -1) {
        perror("VIDIOC_STREAMOFF");
        return -1;
    }
    
    printf("停止采集视频流\n");
    return 0;
}

void v4l2_cleanup(v4l2_device_t *dev) {
    if (!dev) return;
    
    // 取消内存映射
    for (int i = 0; i < dev->buffer_count; i++) {
        if (dev->buffers[i].start && dev->buffers[i].start != MAP_FAILED) {
            munmap(dev->buffers[i].start, dev->buffers[i].length);
        }
    }
    
    // 关闭设备
    if (dev->fd != -1) {
        close(dev->fd);
    }
    
    free(dev);
    printf("清理V4L2设备资源\n");
}

const char* v4l2_get_format_name(unsigned int format) {
    static char name[5];
    name[0] = format & 0xFF;
    name[1] = (format >> 8) & 0xFF;
    name[2] = (format >> 16) & 0xFF;
    name[3] = (format >> 24) & 0xFF;
    name[4] = '\0';
    return name;
}