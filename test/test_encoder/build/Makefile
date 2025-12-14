# # 工具链
# CC = g++

# # 编译选项
# CFLAGS += -Wall -std=c++11 -I /usr/include/x86_64-linux-gnu 

# # 链接选项
# LIBS = /usr/lib/x86_64-linux-gnu/libavformat.so \
#        /usr/lib/x86_64-linux-gnu/libavcodec.so \
#        /usr/lib/x86_64-linux-gnu/libavutil.so \
#        -lswscale

# # 源文件和目标文件
# SRCS = ../main.c
# OBJS = ../build/main.o

# # 编译目标
# TARGET = test

# # 默认目标
# all:${TARGET}

# # 链接生成可执行文件
# ${TARGET}:${OBJS}
# 	${CC} $^ ${CFLAGS} ${LDFLAGS} ${LIBS} -o $@

# # 关键模式规则，生成可重定位目标文件
# ../build/main.o:
# 	${CC} ${CFLAGS} -c ../main.c  -o $@

# clean:
# 	rm ../build/*.o ../build/*.jpg ${TARGER} -rf


# 工具链
CXX = g++
CC = gcc

# 本地目录
INCLUDE_LOCAL = /home/alientek/code/VideoDistanceDetection/include
SRC_LOCAL = /home/alientek/code/VideoDistanceDetection/src

# 编译选项
CXXFLAGS += -Wall -std=c++11 -I /usr/include/x86_64-linux-gnu -I ${INCLUDE_LOCAL}
CFLAGS += -Wall -I /usr/include/x86_64-linux-gnu -I ${INCLUDE_LOCAL}


CFLAGS += -Wall \
		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK \
		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/curl-7.27.0/include/curl	\
		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/libxml2-2.7.2/include \
		-I /home/alientek/code/VideoDistanceDetection/include	\
		-I /home/alientek/code/VideoDistanceDetection/include/sdk
CFLAGS += -I /usr/local/include/opencv4  -I /usr/local/include/opencv4/opencv2 -I /usr/include/eigen3


CXXFLAGS += -Wall \
		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK \
		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/curl-7.27.0/include/curl	\
		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/libxml2-2.7.2/include \
		-I /home/alientek/code/VideoDistanceDetection/include	\
		-I /home/alientek/code/VideoDistanceDetection/include/sdk

# 链接选项
LIBS = /usr/lib/x86_64-linux-gnu/libavformat.so \
       /usr/lib/x86_64-linux-gnu/libavcodec.so \
       /usr/lib/x86_64-linux-gnu/libavutil.so \
       -lswscale -lpthread

# SDK
LDFLAGS += -L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_net_sdk -l Inf_net_lib \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_cgi_lib -l InfCGI \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib -l Inf_fun_lib \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_search_lib -l SearchDevice \
		-lstdc++

LDFLAGS += -L /usr/local/lib -lopencv_imgcodecs -lopencv_highgui -lopencv_videoio -lopencv_imgproc -lopencv_core 


# 源文件和目标文件
# SRCS = ../main.c
# OBJS = ../build/main.o  \
# 		../build/pipeline_common.o \
# 		../build/video_log.o \
# 		../build/video_net_capture.o \
# 		../build/video_config.o

SRCS = ../main.c
OBJS = ../build/main.o \
  	   ../build/video_config.o \
	   ../build/stream_publisher.o \
	   ../build/video_common.o \
 		../build/video_net_capture.o \
		../build/pipeline_common.o \
 	   ../build/video_net_process.o \
	   ../build/image_process.o \
 	   ../build/video_net_encoder.o

# 	   ../build/video_log.o \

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

../build/pipeline_common.o:
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/pipeline_common.cpp  -o $@

# ../build/video_log.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_log.cpp  -o $@

../build/video_net_capture.o:
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_net_capture.cpp  -o $@

../build/video_config.o:
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_config.cpp  -o $@

../build/video_common.o:
	${CXX} ${CFLAGS} -c ${SRC_LOCAL}/video_common.c  -o $@

../build/video_net_process.o:
	${CXX} ${CFLAGS}   -c ${SRC_LOCAL}/video_net_process.c  -o $@

../build/image_process.o:
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/image_process.cpp -o $@

../build/video_net_encoder.o:
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_net_encoder.cpp -o $@ 

../build/stream_publisher.o:
	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/stream_publisher.cpp  -o $@

clean:
	rm ../build/*.o ../build/*.jpg ${TARGET} -rf