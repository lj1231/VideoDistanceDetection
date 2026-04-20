cmake_minimum_required(VERSION 3.10)
project(VideoDistanceDetection_SDK)

# 1. 基础配置
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PROJECT_ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR})

# 路径定义 (请确保和 Makefile 一致)
set(FFMPEG_PATH "/home/firefly/Desktop/code/ffmpeg-rockchip")
set(MQTT_PATH   "${PROJECT_ROOT_DIR}/Third_Party_Lib/mqttclient/libmqttclient-arm")

# 2. 查找依赖
find_package(OpenCV REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(Threads REQUIRED)

# 3. 头文件路径
include_directories(
    ${PROJECT_ROOT_DIR}/include
    ${PROJECT_ROOT_DIR}/include/sdk
    ${FFMPEG_PATH}/include
    ${OpenCV_INCLUDE_DIRS}
    ${EIGEN3_INCLUDE_DIRS}
    # MQTT 头文件
    ${MQTT_PATH}/include/mqtt
    ${MQTT_PATH}/include/mqttclient
    ${MQTT_PATH}/include/common
    ${MQTT_PATH}/include/platform/linux
    ${MQTT_PATH}/include/config
    ${MQTT_PATH}/include/network
    ${MQTT_PATH}/include/mbedtls/wrapper
    ${MQTT_PATH}/include/mbedtls
    ${MQTT_PATH}/include/common/log
)

# 4. 源文件列表 (严格对应 Makefile 的 OBJS)
set(SDK_SOURCES
    ${PROJECT_ROOT_DIR}/src/video_config.cpp
    ${PROJECT_ROOT_DIR}/src/video_common.c
    ${PROJECT_ROOT_DIR}/src/video_v4l2_capture.cpp
    ${PROJECT_ROOT_DIR}/src/pipeline_common.cpp
    ${PROJECT_ROOT_DIR}/src/v4l2_capture.c
    ${PROJECT_ROOT_DIR}/src/video_net_process.c
    ${PROJECT_ROOT_DIR}/src/image_process.cpp
    ${PROJECT_ROOT_DIR}/src/video_net_encoder.cpp
    ${PROJECT_ROOT_DIR}/src/stream_net_publisher.cpp
    ${PROJECT_ROOT_DIR}/src/video_mqtt.c
    ${PROJECT_ROOT_DIR}/src/CircleDetector.cpp
    ${PROJECT_ROOT_DIR}/src/video_net_capture.cpp
)

# ==========================================================
# 【关键修复】强制把这些 .c 文件当做 C++ 编译
# 解决 <cstddef> 找不到和 struct 初始化报错的问题
# ==========================================================
set_source_files_properties(
    ${PROJECT_ROOT_DIR}/src/video_common.c
    ${PROJECT_ROOT_DIR}/src/v4l2_capture.c
    ${PROJECT_ROOT_DIR}/src/video_net_process.c
    ${PROJECT_ROOT_DIR}/src/video_mqtt.c
    PROPERTIES LANGUAGE CXX
)

# 5. 生成 SDK 库
add_library(video_sdk_shared SHARED ${SDK_SOURCES})
set_target_properties(video_sdk_shared PROPERTIES OUTPUT_NAME "video_sdk")

add_library(video_sdk_static STATIC ${SDK_SOURCES})
set_target_properties(video_sdk_static PROPERTIES OUTPUT_NAME "video_sdk")

# 6. 生成可执行文件 (对应 Makefile 的 main.o)
# 假设 main.cpp 在根目录的上级或者 test 目录下，根据你的 Makefile "../main.cpp"
# 这里我假设你把 main.cpp 放在了 test/test_uni_camera 下，请根据实际情况调整路径
if(EXISTS "${PROJECT_ROOT_DIR}/test/test_uni_camera/main.cpp")
    add_executable(test_app ${PROJECT_ROOT_DIR}/test/test_uni_camera/main.cpp)
elseif(EXISTS "${PROJECT_ROOT_DIR}/main.cpp")
    add_executable(test_app ${PROJECT_ROOT_DIR}/main.cpp)
else()
    message(WARNING "Could not find main.cpp, skipping executable build.")
endif()

# 7. 链接依赖
set(THIRD_PARTY_LIBS
    ${FFMPEG_PATH}/lib/libavformat.so
    ${FFMPEG_PATH}/lib/libavcodec.so
    ${FFMPEG_PATH}/lib/libavutil.so
    ${FFMPEG_PATH}/lib/libswresample.so
    ${FFMPEG_PATH}/lib/libswscale.so
    ${PROJECT_ROOT_DIR}/lib/libunivisionsdk.so
    /usr/lib/librockchip_mpp.so
    # 注意：Makefile 用的是预编译的 MQTT 库，这里也保持一致
    ${MQTT_PATH}/lib/libmqttclient.so
    ${OpenCV_LIBS}
    Eigen3::Eigen
    m dl cjson Threads::Threads
)

target_link_libraries(video_sdk_shared ${THIRD_PARTY_LIBS})

if(TARGET test_app)
    target_link_libraries(test_app video_sdk_shared ${THIRD_PARTY_LIBS})
endif()

# 8. 安装规则
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install" CACHE PATH "..." FORCE)
endif()

install(DIRECTORY ${PROJECT_ROOT_DIR}/include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
install(TARGETS video_sdk_shared video_sdk_static DESTINATION lib)
install(FILES ${PROJECT_ROOT_DIR}/lib/libunivisionsdk.so DESTINATION lib)
if(TARGET test_app)
    install(TARGETS test_app DESTINATION bin)
endif()