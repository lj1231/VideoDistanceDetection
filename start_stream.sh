#!/bin/bash

echo "启动nginx服务器..."
# sudo /usr/local/nginx/sbin/nginx
# sleep 2

echo "启动推流端..."
./build/test &
sleep 1

echo "启动拉流端..."
ffplay rtmp://localhost:1935/live/camera