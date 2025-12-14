# # 工具链
# CC = gcc
# CXX = g++

# # 本地目录
# INCLUDE_LOCAL = /home/alientek/code/VideoDistanceDetection/include
# SRC_LOCAL = /home/alientek/code/VideoDistanceDetection/src


# CXXFLAGS += -Wall -std=c++11 -I /usr/include/x86_64-linux-gnu -I ${INCLUDE_LOCAL}
# CFLAGS += -Wall -I /usr/include/x86_64-linux-gnu -I ${INCLUDE_LOCAL}


# CFLAGS += -Wall \
# 		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK \
# 		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/curl-7.27.0/include/curl	\
# 		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/libxml2-2.7.2/include \
# 		-I /home/alientek/code/VideoDistanceDetection/include	\
# 		-I /home/alientek/code/VideoDistanceDetection/include/sdk

# CFLAGS += -I /usr/local/include/opencv4  -I /usr/local/include/opencv4/opencv2 -I /usr/include/eigen3


# # LDFLAGS += -L /lib -lpthread -lm  

# # LDFLAGS += -lavformat -lavcodec -lavutil -lavdevice -lswscale # -L 制定库路径, -l 指定库名
# # LDFLAGS += -L /home/alientek/ffmpeg/build/lib  -lavformat -lavcodec -lavutil -lavdevice -lswscale  # -L 制定库路径, -l 指定库名
# # LDFLAGS += -L /lib/x86_64-linux-gnu -lavformat -lavcodec -lavutil -lswscale -lm # -L 制定库路径, -l 指定库名

# # 编译选项
# LIBS = /usr/lib/x86_64-linux-gnu/libavformat.so \
#        /usr/lib/x86_64-linux-gnu/libavcodec.so \
#        /usr/lib/x86_64-linux-gnu/libavutil.so \
#        -lswscale -lpthread

# # SDK
# LDFLAGS += -L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_net_sdk -l Inf_net_lib \
# 		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_cgi_lib -l InfCGI \
# 		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib -l Inf_fun_lib \
# 		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_search_lib -l SearchDevice \
# 		-lstdc++

# # LDFLAGS = `pkg-config --libs libavcodec libavformat libavutil libswscale` \
# #           -lpthread \
# #           -ldl \
# #           -lm \
# # 		  -lstdc++ -lz -llzma# <--- 确保这一行存在，并且在所有库的最后

# # opencv
# LDFLAGS += -L /usr/local/lib -lopencv_imgcodecs -lopencv_highgui -lopencv_videoio -lopencv_imgproc -lopencv_core 

# # 源文件和目标文件
# SRCS = ../main.c
# OBJS = ../build/main.o \
# 		../build/pipeline_common.o \
# 		../build/video_net_capture.o \
# 	   ../build/video_common.o \
# 	   ../build/video_config.o \
# 	   ../build/video_log.o \
# 	   ../build/video_net_process.o \
# 	   ../build/video_net_encoder.o \
# 	   ../build/image_process.o \
# 	   ../build/stream_publisher.o

# # 编译目标
# TARGET = test

# # 默认目标
# all:${TARGET}

# # 链接生成可执行文件
# ${TARGET}:${OBJS}
# 	${CXX} $^ ${CXXFLAGS} ${LDFLAGS} ${LIBS} -o $@

# # 关键模式规则，生成可重定位目标文件
# ../build/main.o: ../main.c
# 	${CC} ${CFLAGS} -c $<  -o $@

# ../build/video_net_capture.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_net_capture.c  -o $@

# ../build/video_common.o:
# 	${CXX} ${CFLAGS} -c ${SRC_LOCAL}/video_common.c  -o $@
# # 	gcc ${CFLAGS} ${LDFLAGS} -c ${SRC_LOCAL}/video_common.c  -o $@

# ../build/video_config.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_config.c  -o $@

# ../build/pipeline_common.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/pipeline_common.c  -o $@

# ../build/video_log.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_log.c  -o $@

# ../build/video_net_process.o:
# 	${CXX} ${CFLAGS}   -c ${SRC_LOCAL}/video_net_process.c  -o $@

# ../build/image_process.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/image_process.cpp -o $@

# ../build/video_net_encoder.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/video_net_encoder.c -o $@ 

# ../build/stream_publisher.o:
# 	${CXX} ${CFLAGS}  -c ${SRC_LOCAL}/stream_publisher.c  -o $@

# clean:
# 	rm ../build/*.o ../build/*.jpg ${TARGER} -rf



# # # 工具链 - 全部使用g++
# # CXX = g++

# # # 本地目录
# # INCLUDE_LOCAL = /home/alientek/code/VideoDistanceDetection/include
# # SRC_LOCAL = /home/alientek/code/VideoDistanceDetection/src

# # # 编译选项
# # CXXFLAGS += -Wall -std=c++11
# # CXXFLAGS += -I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK \
# # 		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/curl-7.27.0/include/curl \
# # 		-I /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/libxml2-2.7.2/include \
# # 		-I /home/alientek/code/VideoDistanceDetection/include \
# # 		-I /home/alientek/code/VideoDistanceDetection/include/sdk \
# # 		-I /usr/include/x86_64-linux-gnu \
# # 		-I /usr/local/include/opencv4 \
# # 		-I /usr/local/include/opencv4/opencv2 \
# # 		-I /usr/include/eigen3

# # # 链接选项（保持不变）
# # LDFLAGS += -L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_net_sdk -l Inf_net_lib \
# # 		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_cgi_lib -l InfCGI \
# # 		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib -l Inf_fun_lib \
# # 		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_search_lib -l SearchDevice
# # LDFLAGS += -L /lib -lpthread -lm -lstdc++ 
# # LDFLAGS += -L /lib/x86_64-linux-gnu -lavformat -lavcodec -lavutil -lswscale -lm
# # LDFLAGS += -L /usr/local/lib -lopencv_imgcodecs -lopencv_highgui -lopencv_videoio -lopencv_imgproc -lopencv_core 

# # # 目标文件
# # OBJS = ../build/main.o ../build/pipeline_common.o ../build/video_net_capture.o \
# # 	   ../build/video_common.o ../build/video_config.o ../build/video_log.o \
# # 	   ../build/video_net_process.o ../build/video_net_encoder.o ../build/image_process.o ../build/stream_publisher.o

# # # 编译目标
# # TARGET = test

# # all:${TARGET}

# # ${TARGET}:${OBJS}
# # 	${CXX} $^ ${LDFLAGS} -o $@

# # # 所有文件都用g++编译
# # ../build/%.o: ../%.c
# # 	${CXX} ${CXXFLAGS} -c $< -o $@

# # ../build/%.o: ${SRC_LOCAL}/%.c
# # 	${CXX} ${CXXFLAGS} -c $< -o $@

# # ../build/%.o: ${SRC_LOCAL}/%.cpp
# # 	${CXX} ${CXXFLAGS} -c $< -o $@

# # clean:
# # 	rm ../build/*.o ../build/*.jpg ${TARGET} -rf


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
	   /lib/x86_64-linux-gnu/libcurl.so.4 \
	   /usr/local/lib/libiconv.so \
	   -liconv_hook \
       -lswscale -lpthread

# SDK
LDFLAGS += -L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_net_sdk -l Inf_net_lib \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_cgi_lib -l InfCGI \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib -l Inf_fun_lib \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_search_lib -l SearchDevice \
		-lstdc++ \
		-L /home/alientek/code/VideoDistanceDetection/Linux_x64_SDK/curl-7.27.0/lib \
    	-L /lib/x86_64-linux-gnu/  # <--- 添加这一行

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