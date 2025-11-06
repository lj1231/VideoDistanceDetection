
<!-- 启动niginx服务器 -->
sudo /usr/local/nginx/sbin/nginx


<!-- 启动推流端 -->
./build/test

<!-- 启动拉流端 -->
ffplay rtmp://localhost:1935/live/camera

