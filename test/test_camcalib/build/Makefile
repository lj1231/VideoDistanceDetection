# # 工具链
# CC = g++

# LOCAL_PATH = /home/sq/code/UnderwaterCalibration

# # 编译选项
# CFLAGS += -Wall -I ${LOCAL_PATH}/include  -I /usr/local/opencv  -I /usr/local/opencv2 # 头文件搜索路径
# LDFLAGS += -L  /usr/local/lib \
# 			-lopencv_core \
# 			-lopencv_imgcodecs \
# 			-lopencv_highgui \
#             -lopencv_imgproc \
#             -lopencv_calib3d

# # 源文件和目标文件
# SRCS = ../src/main.cpp 

# OBJS = ../build/main.o ../build/camera_calibrator.o

# # 编译目标
# TARGET = test

# # 默认目标
# all:${TARGET}

# # 链接生成可执行文件
# ${TARGET}:${OBJS}
# 	${CC} $^ ${CFLAGS} ${LDFLAGS} -o $@

# # 关键模式规则，生成可重定位目标文件
# ../build/main.o:
# 	${CC} ${CFLAGS} ${LDFLAGS} -c ../main.cpp  -o $@

# ../build/camera_calibrator.o:
# 	${CC} ${CFLAGS} ${LDFLAGS} -c ${LOCAL_PATH}/src/camera_calibrator.cpp  -o $@

# clean:
# 	rm ../build/*.o ${TARGER} -rf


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

LDFLAGS += -L /usr/local/lib -lopencv_imgcodecs -lopencv_highgui -lopencv_videoio -lopencv_imgproc -lopencv_core -lopencv_calib3d

SRCS = ../main.c
# OBJS = ../build/main.o \
#    	   ../build/video_config.o \
#  	   ../build/video_common.o \
#   		../build/video_v4l2_capture.o \
#  		../build/pipeline_common.o \
#  		../build/v4l2_capture.o \
#  		../build/video_net_process.o \
#  		../build/image_process.o \
#  		../build/video_net_encoder.o \
#  		../build/stream_net_publisher.o \
#  		../build/video_mqtt.o \
#  		../build/CircleDetector.o \
# 		../build/video_net_capture.o
OBJS = ../build/main.o ../build/camera_calibrator.o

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

../build/camera_calibrator.o:${SRC_LOCAL}/camera_calibrator.cpp
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/camera_calibrator.cpp  -o $@


clean:
	rm ../build/*.o ../build/*.jpg ${TARGET} -rf