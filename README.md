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