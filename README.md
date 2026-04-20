
<!-- 启动niginx服务器 -->
sudo /usr/local/nginx/sbin/nginx

<!-- 启动推流端 -->
./build/test

<!-- 启动拉流端 -->
ffplay rtmp://localhost:1935/live/stream123

<!-- HTTP服务器测试 -->
test目录下编译test_monitor和test_server项目并执行


sudo apt install libeigen3-dev
sudo apt install libcjson-dev


export LD_LIBRARY_PATH=/home/firefly/Desktop/code/VideoDistanceDetection/lib:$LD_LIBRARY_PATH


<!-- MQTTX install -->
# 下载 ARM64 版本的 MQTTX deb 包
wget https://github.com/emqx/MQTTX/releases/download/v1.9.6/mqttx_1.9.6_arm64.deb