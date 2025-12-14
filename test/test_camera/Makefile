# 工具链
CC = g++

# 编译选项
CFLAGS += -Wall -static -g \
		-I /home/sq/code/VideoDistanceDetection/Linux_x64_SDK \
		-I /home/sq/code/VideoDistanceDetection/Linux_x64_SDK/curl-7.27.0/include/curl	\
		-I /home/sq/code/VideoDistanceDetection/Linux_x64_SDK/libxml2-2.7.2/include \
		-I /home/sq/code/VideoDistanceDetection/include

# LDFLAGS += -L /lib  -lcurl -lcjson -lavformat -lavcodec -lavutil -lavdevice -lswscale -lpthread -lm # -L 制定库路径, -l 指定库名
LDFLAGS += -L /lib -lm \
		-L /home/sq/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_net_sdk -l Inf_net_lib \
		-L /home/sq/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_cgi_lib -l InfCGI \
		-L /home/sq/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_fun_lib -l Inf_fun_lib \
		-L /home/sq/code/VideoDistanceDetection/Linux_x64_SDK/20160906/lib/inf_search_lib -l SearchDevice \
		-lcurl -lavformat -lavcodec -lavutil -lavdevice -lswscale -lpthread

# 源文件和目标文件
SRCS = ../src/main.c 
OBJS = ../test_camera/test_net_camera.o ../test_camera/video_net_capture.o ../test_camera/pipeline_common.o \
	../test_camera/video_config.o 

# 编译目标
TARGET = test_net_camera

# 默认目标
all:${TARGET}

# 链接生成可执行文件
${TARGET}:${OBJS}
	${CC} $^ ${CFLAGS} ${LDFLAGS} -o $@

# 关键模式规则，生成可重定位目标文件
../test_camera/test_net_camera.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../test_camera/test_net_camera.cpp  -o $@


# ../build/video_capture.o:
# 	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_capture.c  -o $@

../test_camera/video_net_capture.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../../src/video_net_capture.c  -o $@

../test_camera/pipeline_common.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../../src/pipeline_common.c  -o $@

# ../test_camera/video_common.o:
# 	${CC} ${CFLAGS} ${LDFLAGS} -c ../../src/video_common.c  -o $@

../test_camera/video_config.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../../src/video_config.c  -o $@

clean:
	rm ../test_camera/*.o ${TARGER} -rf