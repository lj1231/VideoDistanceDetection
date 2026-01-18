
<!-- 启动niginx服务器 -->
sudo /usr/local/nginx/sbin/nginx

<!-- 启动推流端 -->
./build/test

<!-- 启动拉流端 -->
ffplay rtmp://localhost:1935/live/camera

<!-- HTTP服务器测试 -->
test目录下编译test_monitor和test_server项目并执行


<!--  -->
export LD_LIBRARY_PATH=$LD_LIBRARY_PATH:/home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib

ffmpeg -f v4l2 -input_format yuyv422 -video_size 2592x1944 -framerate 5 -i /dev/video0 -c:v libx264 -profile:v constrained_baseline -level:v 3.0 -b:v 500k -g 10 -preset ultrafast -tune zerolatency -vf "scale=960:720" -f flv -rtmp_buffer 1000 rtmp://122.51.125.235:1935/live/stream123

<!-- v4l2 -->
sudo apt install guvcview v4l-utils

sudo apt install libeigen3-dev

sudo apt install libcjson-dev

export LD_LIBRARY_PATH = $LD_LIBRARY_PATH:/home/firefly/Desktop/code/VideoDistanceDetection/lib/libunivisionsdk.so

export LD_LIBRARY_PATH=/home/firefly/Desktop/code/VideoDistanceDetection/lib:$LD_LIBRARY_PATH


<!-- MQTTX install -->
# 下载 ARM64 版本的 MQTTX deb 包
wget https://github.com/emqx/MQTTX/releases/download/v1.9.6/mqttx_1.9.6_arm64.deb
