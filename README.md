# 清除 eth0 旧的 IP 
sudo ip addr flush dev eth0

# 给 eth0 分配新 IP 和子网掩码 (/24 代表 255.255.255.0)
sudo ip addr flush dev eth0


# 清除 eth1 可能存在的旧 IP
sudo ip addr flush dev eth1

# 给 eth1 分配新 IP
sudo ip addr add 192.168.1.18/24 dev eth1

make -j4 && ./test

<!-- 启动nginx服务器 -->
sudo /usr/local/nginx/sbin/nginx

<!-- 启动推流端 -->
./build/test

<!-- 启动拉流端 -->
ffplay rtmp://localhost:1935/live/stream123

ffmpeg -i rtmp://localhost:1935/live/stream123 -f null -

export LD_LIBRARY_PATH=/home/firefly/Desktop/code/VideoDistanceDetection/lib:$LD_LIBRARY_PATH

<!-- MQTTX install -->
# 下载 ARM64 版本的 MQTTX deb 包
wget https://github.com/emqx/MQTTX/releases/download/v1.9.6/mqttx_1.9.6_arm64.deb





# v5 实时性修复替换说明

目标：解决“EDGE 时间戳基本同步，但伸手挡住相机后视频画面约 20 秒才变化”的问题。

核心策略：实时视频宁愿丢帧，也不要排队处理旧帧。

## 替换文件

```text
include/pipeline_common.h        -> VideoDistanceDetection/include/pipeline_common.h
src/pipeline_common.cpp          -> VideoDistanceDetection/src/pipeline_common.cpp
src/video_net_capture.cpp        -> VideoDistanceDetection/src/video_net_capture.cpp
src/video_net_process.c          -> VideoDistanceDetection/src/video_net_process.c
src/video_net_encoder.cpp        -> VideoDistanceDetection/src/video_net_encoder.cpp
test/test_handware/main.cpp      -> VideoDistanceDetection/test/test_handware/main.cpp
config/video_config.txt          -> VideoDistanceDetection/config/video_config.txt
```

## 主要改动

1. `pipeline_common` 增加：
   - `buffer_try_push()`：队列满立即返回，不阻塞。
   - `buffer_try_pop()`：队列空立即返回，不阻塞。
   - `buffer_abort()`：关闭时唤醒阻塞线程。
   - `image_frame_release()`：统一释放 ImageFrame 中的 data、avframe、packets。

2. `video_net_capture.cpp`：
   - 相机 SDK 回调 `OnRealplayData()` 改为非阻塞入队。
   - capture_to_process 队列满时直接丢帧，避免 SDK 回调阻塞，防止 SDK 内部积压旧视频帧。

3. `video_net_process.c`：
   - 处理线程只处理输入队列中的最新帧。
   - process_to_encoder 队列满时直接丢当前处理结果，不阻塞。

4. `video_net_encoder.cpp`：
   - 编码线程只编码输入队列中的最新帧。
   - 关闭时通过 `buffer_abort()` 唤醒阻塞线程。

5. `main.cpp`：
   - 关闭顺序改为：MQTT -> capture -> process -> encoder。
   - 先停数据源，避免关闭时相机回调继续写队列。

6. `video_config.txt`：
   - `streamSmooth` 从 `90` 改为 `0`，降低相机端平滑/缓存倾向。

## 编译建议

```bash
cd ~/Desktop/code/VideoDistanceDetection/test/test_handware
rm -rf build
mkdir build
cd build
cmake ..
make -j4
```

## 验证方法

1. 启动边缘端程序。
2. 浏览器打开视频页面。
3. 用手快速遮挡相机。
4. 观察画面变化是否从约 20 秒延迟降低到 1~2 秒内。

如果画面变得实时但偶尔卡顿或跳帧，这是正常现象，因为该版本优先保证低延迟而不是完整处理每一帧。
