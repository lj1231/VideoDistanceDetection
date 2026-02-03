
<!-- 启动niginx服务器 -->
sudo /usr/local/nginx/sbin/nginx

<!-- 启动推流端 -->
./build/test

<!-- 启动拉流端 -->
ffplay rtmp://localhost:1935/live/stream123

<!-- HTTP服务器测试 -->
test目录下编译test_monitor和test_server项目并执行


<!--  -->
export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:/home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib

ffmpeg -f v4l2 -input_format yuyv422 -video_size 2592x1944 -framerate 5 -i /dev/video0 -c:v libx264 -profile:v constrained_baseline -level:v 3.0 -b:v 500k -g 10 -preset ultrafast -tune zerolatency -vf "scale=960:720" -f flv -rtmp_buffer 1000 rtmp://localhost:1935/live/stream123

<!-- v4l2 -->
sudo apt install guvcview v4l-utils

sudo apt install libeigen3-dev

sudo apt install libcjson-dev

export LD_LIBRARY_PATH = $LD_LIBRARY_PATH:/home/firefly/Desktop/code/VideoDistanceDetection/lib/libunivisionsdk.so

export LD_LIBRARY_PATH=/home/firefly/Desktop/code/VideoDistanceDetection/lib:$LD_LIBRARY_PATH


<!-- MQTTX install -->
# 下载 ARM64 版本的 MQTTX deb 包
wget https://github.com/emqx/MQTTX/releases/download/v1.9.6/mqttx_1.9.6_arm64.deb


运行



./configure \
  --prefix=/home/firefly/Desktop/code/ffmpeg-rockchip \
  --arch=arm64 \
  --target-os=linux \
  --enable-gpl \
  --enable-shared \
  --disable-static \
  --enable-rkmpp \
  --enable-version3 \
  --enable-libdrm \
  --enable-encoder=h264_rkmpp \
  --enable-decoder=h264_rkmpp \
  --enable-encoder=hevc_rkmpp \
  --enable-decoder=hevc_rkmpp \
  --enable-libx264 \
  --extra-cflags="-I/usr/include/rockchip -I/usr/include/drm" \
  --extra-ldflags="-L/usr/lib -lrockchip_mpp -lrockchip_vpu -L/usr/lib/aarch64-linux-gnu -ldrm"


./configure \
  --prefix=/home/firefly/Desktop/code/ffmpeg-rockchip \
  --arch=arm64 \
  --target-os=linux \
  --enable-gpl \
  --enable-shared \
  --disable-static \
  --enable-rkmpp \
  --enable-version3 \
  --enable-libdrm \
  --enable-encoder=h264_rkmpp \
  --enable-decoder=h264_rkmpp \
  --enable-encoder=hevc_rkmpp \
  --enable-decoder=hevc_rkmpp \
  --enable-libx264 \
  --extra-cflags="-I/usr/include/rockchip -I/usr/include/drm" \
  --extra-ldflags="-L/usr/lib/aarch64-linux-gnu -ldrm -Wl,-rpath=/usr/lib /usr/lib/librockchip_mpp.so /usr/lib/librockchip_vpu.so" \
  --extra-libs="-lpthread -lm -ldl" \
  --disable-pkg-config
