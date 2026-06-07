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
ffplay rtmp://124.222.152.82:1935/live/stream123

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


## 验证方法

1. 启动边缘端程序。
2. 浏览器打开视频页面。
3. 用手快速遮挡相机。
4. 观察画面变化是否从约 20 秒延迟降低到 1~2 秒内。

如果画面变得实时但偶尔卡顿或跳帧，这是正常现象，因为该版本优先保证低延迟而不是完整处理每一帧。



# v7 全图检测 + 测点框过滤上传说明

## 目标

在 v5 实时性修复基础上整合新的测点逻辑：

1. 边缘端始终对整幅图像进行椭圆检测。
2. 视频画面始终显示全图检测到的全部椭圆结果。
3. ROI/测点框不再用于限制检测区域，而是用于筛选需要上传的位置数据。
4. 当服务器没有下发测点框时，边缘端不发布 `/distance` 位置数据。
5. 当服务器下发测点框后，边缘端只发布“椭圆中心位于测点框内部”的椭圆位置数据。
6. 每个测点框默认最多上传一个椭圆，取该框内面积最大的有效椭圆，使曲线 ID 与前端 P1/P2 等测点一一对应。
7. 保留 v5 的低延迟策略：队列满丢帧、处理最新帧、编码最新帧。

## 替换文件

### 边缘计算机端

```text
edge/src/image_process.cpp      -> VideoDistanceDetection/src/image_process.cpp
edge/src/video_net_process.c    -> VideoDistanceDetection/src/video_net_process.c
edge/include/video_net_process.h -> VideoDistanceDetection/include/video_net_process.h
edge/src/video_mqtt.c           -> VideoDistanceDetection/src/video_mqtt.c
edge/config/video_config.txt    -> VideoDistanceDetection/config/video_config.txt
```

其中真正的测点逻辑修改集中在 `image_process.cpp`。

`video_net_process.c`、`video_net_process.h`、`video_mqtt.c` 保持 v5 结构，随包提供是为了形成完整 v7 文件集。

### 服务器端

```text
server/app.py                   -> 服务器 Flask 后端 app.py
server/templates/index.html     -> Flask 模板 index.html
```

如果你的服务器模板文件不是 `templates/index.html`，请按实际路径替换。

## 数据逻辑

### 没有测点框

```text
相机画面 -> 全图检测全部椭圆 -> 视频显示全部椭圆
                                  -> 不写入 distance[]
                                  -> MQTT 不发布 /distance
                                  -> 前端曲线为空
```

### 有测点框

```text
相机画面 -> 全图检测全部椭圆 -> 视频显示全部椭圆
                                  -> 判断椭圆中心是否在测点框内
                                  -> 每个测点框取框内最大有效椭圆
                                  -> 写入 distance[]
                                  -> MQTT 发布 /distance points[]
                                  -> 前端显示对应测点曲线
```

## MQTT /distance 格式

```json
{
  "type": "measure_points_data",
  "id": "1",
  "ts": 123456789,
  "xplacement": 0.12,
  "yplacement": -0.03,
  "zplacement": 6.5,
  "count": 1,
  "points": [
    {
      "id": 1,
      "valid": true,
      "ts": 123456789,
      "xplacement": 0.12,
      "yplacement": -0.03,
      "zplacement": 6.5
    }
  ]
}
```

没有测点框或没有框内椭圆时，边缘端不发布该报文。


## 验证建议

1. 启动边缘端程序和服务器。
2. 不创建测点框，观察视频中是否能显示全图全部椭圆，但曲线为空。
3. 创建并下发一个测点框，框住一个椭圆中心。
4. 观察 `/distance` 是否开始出现该测点 ID 的数据，前端曲线是否开始刷新。
5. 清空测点框，确认曲线清空，边缘端停止发布位置数据。



# v7.2 延迟定位增强日志版本

本版本基于 v7.1：保留“全图检测 + 测点框内结果上传 + 右上角红色时间戳”。新增延迟定位日志，用于判断延迟发生在处理前、图像算法、编码推流前还是浏览器端。

## 替换文件

```text
src/image_process.cpp      -> 增加 [LAT][image] 阶段耗时日志
src/video_net_process.c    -> 增加 [LAT][process] 队列/处理/推送日志
src/video_net_encoder.cpp  -> 增加 [LAT][encoder] 编码写包日志
config/video_config.txt    -> streamSmooth 保持 90
```

## 日志含义

### [LAT][image]

示例：

```text
[LAT][image] fn=5240 packet=12345 img=1920x1080 cap_age_in=12.30ms cap_age_out=58.90ms decode=4.20ms detect_filter=38.10ms draw_ts_convert=6.30ms total=49.70ms markers=2 count=1
```

含义：

- `cap_age_in`：从相机 SDK 回调收到该帧到开始图像处理的时间。
- `cap_age_out`：从相机 SDK 回调收到该帧到图像处理完成、转成 AVFrame 的时间。
- `decode`：H.264 解码到 BGR Mat 的耗时。
- `detect_filter`：全图椭圆检测 + 测点框过滤 + 位姿估计耗时。
- `draw_ts_convert`：绘制右上角时间戳 + BGR 转 YUV/AVFrame 的耗时。
- `total`：本函数总耗时。
- `markers`：测点框内最终匹配到的有效 marker 数。
- `count`：写入 distance[]、准备 MQTT 发布的数量。

### [LAT][process]

示例：

```text
[LAT][process] fn=5240 dropped=1 in_q_after_drain=0 out_q_before=0 out_q_after=1 cap_age_before=10.00ms cap_age_after_process=60.00ms cap_age_after_push=60.20ms process=50.00ms push=0.05ms push_ok=1 count=1
```

含义：

- `dropped`：处理线程为追最新帧丢掉的旧帧数量。偶尔为 1 正常；持续较大说明处理跟不上。
- `in_q_after_drain`：处理线程清空旧帧后输入队列剩余数量，正常应接近 0。
- `out_q_before/out_q_after`：推给编码器前后输出队列长度。
- `cap_age_after_push`：该帧进入编码队列时，距离 SDK 回调收到帧已经过去多久。
- `process`：图像处理总耗时。
- `push_ok=0`：编码队列满，该帧被丢弃。

### [LAT][encoder]

示例：

```text
[LAT][encoder] fn=5240 pts=100 dropped=0 in_q_after_drain=0 cap_age_before_encode=65.00ms cap_age_after_write=70.00ms write=5.00ms w=1920 h=1080
```

含义：

- `cap_age_before_encode`：编码器准备编码时，该帧距离 SDK 回调时间多久。
- `cap_age_after_write`：编码器写入 RTMP 后，该帧距离 SDK 回调时间多久。
- 如果这个值很小但网页仍旧慢，延迟在 Nginx/HTTP-FLV/浏览器缓存。

## 判断规则

1. `cap_age_in` 已经很大：问题在相机 SDK 输出、capture 队列或相机内部缓存。
2. `decode/detect_filter/draw_ts_convert` 很大：问题在边缘端解码/检测/转换。
3. `[process] out_q_before` 经常为满，`push_ok=0`：编码器跟不上。
4. `[encoder] cap_age_after_write` 很小，但网页变化慢：问题在 RTMP/Nginx/HT

TP-FLV/浏览器。
5. 红色时间戳与电脑时间接近，但画面内容变化慢：时间戳加得靠后，说明后半段低延迟；旧画面更可能来自相机/SDK 输出缓存。


# v7.3 可替换文件包

## v7.3 修改目标

1. 时间戳精简：只保留边缘端处理完成时间，即视频右上角红色时间戳。
2. MQTT `/distance` 中 `ts` 改为边缘端处理完成时间，单位 ms；同时新增 `time_str`，格式为 `YYYY-MM-DD HH:MM:SS.mmm`。
3. 删除 v7.2 中用于延迟定位的 `[LAT]` 日志和相关延迟计算变量。
4. ROI 配置统一为多测点格式：`{"roi_type":"measure_points","count":n,"points":[...]}`。
5. 删除边缘端 `video_mqtt.c::handle_roi_config()` 中旧单 ROI 格式兼容逻辑。
6. 前端曲线横轴优先使用边缘端红色时间戳。

## 替换路径

### 边缘端 VideoDistanceDetection

```text
include/video_net_process.h  -> include/video_net_process.h
src/video_net_capture.cpp    -> src/video_net_capture.cpp
src/video_net_process.c      -> src/video_net_process.c
src/image_process.cpp        -> src/image_process.cpp
src/video_mqtt.c             -> src/video_mqtt.c
src/video_net_encoder.cpp    -> src/video_net_encoder.cpp
config/video_config.txt      -> config/video_config.txt
```

### 服务器 kdy_server

```text
app.py                       -> app.py
templates/index.html         -> templates/index.html
```

## 编译边缘端

```bash
cd ~/Desktop/code/VideoDistanceDetection/test/test_handware
rm -rf build
mkdir build
cd build
cmake ..
make -j4
./test
```

## MQTT 数据格式示例

```json
{
  "type": "measure_points_data",
  "id": "1",
  "ts": 1780801234567,
  "time_str": "2026-06-07 09:30:34.567",
  "xplacement": -0.027794,
  "yplacement": 0.031451,
  "zplacement": 3.133274,
  "count": 1,
  "points": [
    {
      "id": 1,
      "valid": true,
      "ts": 1780801234567,
      "time_str": "2026-06-07 09:30:34.567",
      "xplacement": -0.027794,
      "yplacement": 0.031451,
      "zplacement": 3.133274
    }
  ]
}
```