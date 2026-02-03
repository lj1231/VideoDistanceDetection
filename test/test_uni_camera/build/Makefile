# 工具链
CXX = g++
CC = gcc

# 本地目录
PATH_LOCAL = /home/firefly/Desktop/code/VideoDistanceDetection
PATH_THIRD = ${PATH_LOCAL}/Third_Party_Lib

INCLUDE_LOCAL = ${PATH_LOCAL}/include
SRC_LOCAL = ${PATH_LOCAL}/src

# 编译选项
CXXFLAGS += -Wall -g -std=c++17 -I /usr/include/x86_64-linux-gnu -I ${INCLUDE_LOCAL} -I ${INCLUDE_LOCAL}/sdk -I /home/firefly/Desktop/code/ffmpeg-rockchip/include
CFLAGS += -Wall -g -I /usr/include/x86_64-linux-gnu -I ${INCLUDE_LOCAL} -I ${INCLUDE_LOCAL}/sdk -I /home/firefly/Desktop/code/ffmpeg-rockchip/include

CFLAGS += -I /usr/include/opencv4  -I /usr/include/opencv4/opencv2 -I /usr/include/eigen3
CXXFLAGS += -I /usr/include/opencv4  -I /usr/include/opencv4/opencv2 -I /usr/include/eigen3

# MQTT
PATH_MQTT = ${PATH_THIRD}/mqttclient/libmqttclient-arm

CFLAGS += -I ${PATH_MQTT}/include/mqtt \
		-I ${PATH_MQTT}/include/mqttclient \
		-I ${PATH_MQTT}/include/common \
		-I ${PATH_MQTT}/include/platform/linux \
		-I ${PATH_MQTT}/include/config \
		-I ${PATH_MQTT}/include/network \
		-I ${PATH_MQTT}/include/mbedtls/wrapper \
		-I ${PATH_MQTT}/include/mbedtls \
		-I ${PATH_MQTT}/include/common/log

CXXFLAGS += -I ${PATH_MQTT}/include/mqtt \
		-I ${PATH_MQTT}/include/mqttclient \
		-I ${PATH_MQTT}/include/common \
		-I ${PATH_MQTT}/include/platform/linux \
		-I ${PATH_MQTT}/include/config \
		-I ${PATH_MQTT}/include/network \
		-I ${PATH_MQTT}/include/mbedtls/wrapper \
		-I ${PATH_MQTT}/include/mbedtls \
		-I ${PATH_MQTT}/include/common/log

LDFLAGS += ${PATH_MQTT}/lib/libmqttclient.so

# 链接选项
# LIBS = /usr/lib/aarch64-linux-gnu/libavformat.so \
#        /usr/lib/aarch64-linux-gnu/libavcodec.so \
#        /usr/lib/aarch64-linux-gnu/libavutil.so \
# 	   /home/firefly/Desktop/code/VideoDistanceDetection/lib/libunivisionsdk.so \
#        -lswscale -lpthread -lm -lcjson
MPP_SO = /usr/lib/librockchip_mpp.so
LIBS = /home/firefly/Desktop/code/ffmpeg-rockchip/lib/libavformat.so \
       /home/firefly/Desktop/code/ffmpeg-rockchip/lib/libavcodec.so \
       /home/firefly/Desktop/code/ffmpeg-rockchip/lib/libavutil.so \
       /home/firefly/Desktop/code/ffmpeg-rockchip/lib/libswresample.so \
	   /home/firefly/Desktop/code/VideoDistanceDetection/lib/libunivisionsdk.so \
       -lswscale -lpthread -lm -lcjson ${MPP_SO}


# SDK
LDFLAGS += -lstdc++ \
		-L ${PATH_LOCAL}/lib -lunivisionsdk \
    	-L /lib/x86_64-linux-gnu/

LDFLAGS += -L /usr/local/lib -lopencv_imgcodecs -lopencv_highgui -lopencv_videoio -lopencv_imgproc -lopencv_core 

SRCS = ../main.c
OBJS = ../build/main.o \
   	   ../build/video_config.o \
 	   ../build/video_common.o \
  		../build/video_v4l2_capture.o \
 		../build/pipeline_common.o \
 		../build/v4l2_capture.o \
 		../build/video_net_process.o \
 		../build/image_process.o \
 		../build/video_net_encoder.o \
 		../build/stream_net_publisher.o \
 		../build/video_mqtt.o \
 		../build/CircleDetector.o \
		../build/video_net_capture.o

# 编译目标
TARGET = test

# 默认目标
all:${TARGET}

# 链接生成可执行文件（使用 g++ 链接以支持 C++ 标准库）
${TARGET}:${OBJS}
	${CXX} $^ ${CXXFLAGS} ${LDFLAGS}  -o $@ ${LIBS}

# 使用 gcc 编译 C 文件
../build/main.o: ../main.cpp
	${CXX} ${CFLAGS} -c $< -o $@

../build/pipeline_common.o:${SRC_LOCAL}/pipeline_common.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/pipeline_common.cpp  -o $@

# ../build/video_log.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_log.cpp  -o $@

../build/video_v4l2_capture.o:${SRC_LOCAL}/video_v4l2_capture.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_v4l2_capture.cpp  -o $@

../build/video_config.o:${SRC_LOCAL}/video_config.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_config.cpp  -o $@

../build/video_common.o:${SRC_LOCAL}/video_common.c
	${CXX} ${CFLAGS} -c ${SRC_LOCAL}/video_common.c  -o $@

../build/v4l2_capture.o:${SRC_LOCAL}/v4l2_capture.c
	${CXX} ${CFLAGS} -c ${SRC_LOCAL}/v4l2_capture.c  -o $@

../build/video_net_process.o:${SRC_LOCAL}/video_net_process.c
	${CXX} ${CFLAGS}   -c ${SRC_LOCAL}/video_net_process.c  -o $@

../build/image_process.o:${SRC_LOCAL}/image_process.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/image_process.cpp -o $@

../build/video_net_encoder.o:${SRC_LOCAL}/video_net_encoder.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_net_encoder.cpp -o $@ 

../build/stream_net_publisher.o:${SRC_LOCAL}/stream_net_publisher.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/stream_net_publisher.cpp  -o $@

../build/video_mqtt.o:${SRC_LOCAL}/video_mqtt.c
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_mqtt.c  -o $@

../build/CircleDetector.o:${SRC_LOCAL}/CircleDetector.cpp
	${CXX} ${CXXFLAGS}  -c ${SRC_LOCAL}/CircleDetector.cpp  -o $@

../build/video_net_capture.o:${SRC_LOCAL}/video_net_capture.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_net_capture.cpp -o $@ 

clean:
	rm ../build/*.o ../build/*.jpg ${TARGET} -rf