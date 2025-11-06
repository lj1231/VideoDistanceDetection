# 工具链
CC = gcc

# 编译选项
CFLAGS += -Wall -I ../include  -I /usr/include/x86_64-linux-gnu/libavutil # 头文件搜索路径
LDFLAGS += -L /lib  -lpthread  -lcurl -lcjson -lavformat -lavcodec -lavutil -lavdevice -lswscale -lpthread -lm # -L 制定库路径, -l 指定库名

# 源文件和目标文件
SRCS = ../src/main.c ../src/video_capture.c ../src/video_common.c \
	   ../src/video_config.c ../src/video_encoder.c ../src/format_converter.c \
	   ../src/stream_publisher.c ../src/video_monitor.c
OBJS = ../build/main.o ../build/video_capture.o ../build/video_common.o \
       ../build/video_config.o ../build/video_encoder.o ../build/format_converter.o \
	   ../build/stream_publisher.o ../build/video_monitor.o

# 编译目标
TARGET = test_monitor

# 默认目标
all:${TARGET}

# 链接生成可执行文件
${TARGET}:${OBJS}
	${CC} $^ ${CFLAGS} ${LDFLAGS} -o $@

# 关键模式规则，生成可重定位目标文件
../build/main.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../test/test_monitor.c  -o $@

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

../build/video_monitor.o:
	${CC} ${CFLAGS} ${LDFLAGS} -c ../src/video_monitor.c  -o $@

clean:
	rm ../build/*.o ${TARGER} -rf