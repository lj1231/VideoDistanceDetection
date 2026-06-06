CXX = g++

PATH_LOCAL = /home/firefly/Desktop/code/VideoDistanceDetection
INCLUDE_LOCAL = ${PATH_LOCAL}/include
SRC_LOCAL = ${PATH_LOCAL}/src

OPT_FLAGS = \
    -march=native \
    -mtune=native \
    -ffast-math \
    -fomit-frame-pointer

CXXFLAGS += -Wall -O2 ${OPT_FLAGS} -std=c++17 \
    -I ${INCLUDE_LOCAL} \
    -I ${INCLUDE_LOCAL}/sdk

LDFLAGS += \
    -L ${PATH_LOCAL}/lib \
    ${PATH_LOCAL}/lib/libunivisionsdk.so \
    -lpthread \
    -ldl \
    -lm

TARGET = capture_dataset

OBJS = \
    ../build/main.o \
    ../build/video_config.o

all: ${TARGET}

${TARGET}: ${OBJS}
	${CXX} $^ ${CXXFLAGS} ${LDFLAGS} -o $@

../build/main.o: ../main.cpp
	${CXX} ${CXXFLAGS} -c $< -o $@

../build/video_config.o: ${SRC_LOCAL}/video_config.cpp
	${CXX} ${CXXFLAGS} -c $< -o $@

clean:
	rm -f ../build/*.o ${TARGET}
