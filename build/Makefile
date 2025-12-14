# 工具链
CC = gcc

# 编译选项
CFLAGS += -Wall -I ../include  -I /usr/include/x86_64-linux-gnu/libavutil \
		-I /home/sq/code/VideoDistanceDetection/include/sdk	\

LDFLAGS += -L /lib  -lpthread  -lavformat -lavcodec -lavutil -lavdevice -lswscale -lpthread -lm # -L 制定库路径, -l 指定库名
LDFLAGS += -L /usr/local/lib  -lavformat -lavcodec -lavutil -lavdevice -lswscale -lpthread -lm # -L 制定库路径, -l 指定库名

# 源文件和目标文件
SRCS = ../src/main.c ../src/video_capture.c ../src/video_common.c \
	   ../src/video_config.c ../src/video_encoder.c ../src/format_converter.c \
	   ../src/stream_publisher.c ../src/video_log.c
OBJS = ../build/main.o ../build/video_capture.o ../build/video_common.o \
       ../build/video_config.o ../build/video_encoder.o ../build/format_converter.o \
	   ../build/stream_publisher.o ../build/video_log.o ../build/video_net_encoder.o \
	   ../build/pipeline_common.o

# 编译目标
TARGET = test

# 默认目标
all:${TARGET}

# 链接生成可执行文件
${TARGET}:${OBJS}
	${CC} $^ ${CFLAGS} ${LDFLAGS} -o $@

# 关键模式规则，生成可重定位目标文件
../build/main.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/main.c  -o $@

../build/video_capture.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_capture.c  -o $@

../build/video_common.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_common.c  -o $@

../build/video_config.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_config.c  -o $@

../build/video_encoder.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_encoder.c  -o $@

../build/format_converter.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/format_converter.c  -o $@

../build/stream_publisher.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/stream_publisher.c  -o $@

../build/video_log.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_log.c  -o $@

../build/video_net_encoder.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_net_encoder.c  -o $@

../build/pipeline_common.o:
	${CC} ${CFLAGS}  -c ../src/pipeline_common.c  -o $@

clean:
	rm ../build/*.o ${TARGER} -rf