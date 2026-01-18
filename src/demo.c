#include "sdk.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#if _WIN32 || WIN32
#define UNIV_CALLBACK __stdcall
#include <windows.h>
#define msleep(x) Sleep(x)
#else
#define UNIV_CALLBACK
#include <unistd.h>
#define msleep(x) usleep((x) * 1000)
#endif

static void UNIV_CALLBACK OnException(uint32_t event, uint64_t userID) {
    switch (event) {
    case EXCEPTION_KEEP_ALIVE: { // 保活失败，设备断开连接
        printf("userid[%" PRIx64 "] keepalive failed, need relogin\n", userID);
    } break;
    case EXCEPTION_SESSION_CLOSE: { // 会话断开连接
        printf("session[%" PRIx64 "] closed\n", userID);
    } break;
    default:
        break;
    }
}

/******************* 预览部分 ***********************/
static void UNIV_CALLBACK OnRealplayData(uint64_t playHandle, uint8_t dataType, uint8_t* pData, uint32_t dataSize) {
    printf("码流回调：句柄[%" PRIx64 "] 数据类型[%c] 大小[%u]\n", playHandle, dataType, dataSize);
    // static FILE* fp;
    // if (!fp) {
    //     fp = fopen("record.h264", "wb+");
    // }
    // if (fp) {
    //     fwrite(pData, dataSize, 1, fp);
    // } else {
    //     sprintf((char*)stderr, "create file failed!!!\n");
    // }
}

static int32_t test_play(uint64_t userID) {
    uint64_t playHandle;
    int32_t ret = UNIV_DEV_RealPlay(userID, 0, MAIN, (UNIV_RealDataCallBack)OnRealplayData, &playHandle);
    printf("预览码流[%d] 句柄[%" PRIx64 "]\n", ret, playHandle);
    if (!ret) {
        while ('q' != getchar())
            ;
        ret = UNIV_DEV_StopRealPlay(playHandle);
        printf("StopRealPlay retCode[%d]\n", ret);
    }
    return ret;
}

static void UNIV_CALLBACK OnTalklData(uint64_t talkHandle, uint8_t dataType, void* pData, uint32_t dataSize) {
    printf("对讲数据回调：句柄[%" PRIx64 "] 内容: ", talkHandle);
    for (uint32_t i = 0; i < dataSize; i++) {
        printf("%02X ", *((char*)pData + i) & 0xFF);
    }
    printf("\n");
}

static int32_t test_talk(uint64_t userID) {
    printf(">>>>>>> 开始对讲\n");
    int ret = -1;
    // 先确定音频编码, 需要发送与相机音频编码相同的音频数据
    UNIV_DEV_AUDIO_ENC_PARAM enc = {0};
    UNIV_DEV_GetConfig(userID, UNIV_CFG_AUDIO_ENCODE, &enc, sizeof(enc));

    uint64_t handle = 0;
    ret = UNIV_DEV_StartTalkback(userID, (UNIV_RealDataCallBack)OnTalklData, &handle);
    printf("开启对讲通道[%d] 句柄[%" PRIx64 "]\n", ret, handle);
    if (!ret && handle) {
        uint32_t len;
        char buf[320];
        FILE* fp = fopen("test.pcma", "r");
        while (0 < (len = fread(buf, 1, sizeof(buf), fp))) {
            if (7 == enc.audioEncType) { // AAC格式需要4个字节的长度头，小端
                uint8_t* p = (uint8_t*)&len;
                uint32_t _len_ = p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0];
                UNIV_DEV_TalkbackSend(handle, &_len_, 4);
            }
            UNIV_DEV_TalkbackSend(handle, buf, len);
            msleep(40); // 采样率8k
        }
        fclose(fp);
        ret = UNIV_DEV_StopTalkback(handle);
        printf("关闭对讲通道[%d]\n", ret);
    }
    return ret;
}

/******************* 抓图部分 ***********************/

static void write_file(const char* name, const void* ptr, int len) {
    FILE* fp = fopen(name, "wb+");
    if (fp) {
        fwrite(ptr, len, 1, fp);
        fclose(fp);
    } else {
        sprintf((char*)stderr, "create file %s failed!!!\n", name);
    }
}

static void UNIV_CALLBACK OnSnapData(uint64_t snapHandle, uint8_t dataType, UNIV_DEV_SNAP_DATA* pData, uint32_t dataSize) {
    printf("抓图回调：句柄[%" PRIx64 "] 宽[%hd] 高[%hd] 大小[%u] pts[%" PRIu64 "]\n", snapHandle, pData->width, pData->height, pData->dataSize, pData->pts);
    static int cnt = 0;
    char name[100];
    snprintf(name, sizeof(name), "%d_%d.jpg", dataType, cnt++);
    write_file(name, pData->data, pData->dataSize);
}

static int32_t test_snap(uint64_t userID) {
    printf(">>>>>>> 开始定时抓图 输入 q 退出 \n");
    int32_t ret = -1;
    do {
        UNIV_DEV_SNAP_PARAM cfg;
        memset(&cfg, 0, sizeof(cfg));
        // 获取配置
        ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_SNAP, &cfg, sizeof(cfg));
        printf("抓图配置:\n获取配置[%d]\n", ret);

        // 设置配置
        cfg.fps = 20;
        cfg.resolution.width = 1920;
        cfg.resolution.height = 1080;
        cfg.quality = 60;
        ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_SNAP, &cfg, sizeof(cfg));
        printf("设置配置[%d]\n", ret);

        // 开始抓图
        uint64_t snapHandle;
        ret = UNIV_DEV_StartSnap(userID, 0, (UNIV_RealDataCallBack)OnSnapData, &snapHandle);
        printf("开始抓图[%d] 句柄[%" PRIx64 "]\n", ret, snapHandle);
        if (!ret) {
            while ('q' != getchar())
                ;
            ret = UNIV_DEV_StopSnap(snapHandle);
            printf("结束抓图[%d]\n", ret);
        }
    } while (0);
    return ret;
}

static int32_t test_snapOnce(uint64_t userID) {
    printf(">>>>>>> 开始抓图 \n");
    int32_t ret = UNIV_DEV_SnapOnce(userID, 0, (UNIV_RealDataCallBack)OnSnapData, 99, 0, 0);
    printf("抓图[%d]\n", ret);
    return ret;
}

static int32_t test_ptz(uint64_t userID) {
    int ret = -1;
    {
        UNIV_DEV_PTZ_SCOPE_PARAM cfg;
        ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_PTZ_SCOPE, &cfg, sizeof(cfg));
        printf("ptz 范围[%d] pan[%d, %d] tilt[%d, %d] zoom[%d, %d]\n", ret, cfg.panPosMin, cfg.panPosMax, cfg.tiltPosMin, cfg.tiltPosMax, cfg.zoomPosMin, cfg.zoomPosMax);
    }
    do {
        UNIV_DEV_PTZ_POS_PARAM cfg;
        memset(&cfg, 0, sizeof(cfg));
        ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_PTZ_POS, &cfg, sizeof(cfg));
        printf("GET ptz [%d] focus[%d] pan[%d] tilt[%d] zoom[%d]\n", ret, cfg.focusPos, cfg.panPos, cfg.tiltPos, cfg.zoomPos);
        cfg.action = 2;
        printf("input P T:\n");
        scanf("%d %d", &cfg.panPos, &cfg.tiltPos);
        ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_PTZ_POS, &cfg, sizeof(cfg));
        printf("SET ptz [%d] focus[%d] pan[%d] tilt[%d] zoom[%d]\n", ret, cfg.focusPos, cfg.panPos, cfg.tiltPos, cfg.zoomPos);
    } while ('q' != getchar());

    return ret;
}

static void UNIV_CALLBACK OnSerialData(uint64_t serialHandle, uint8_t dataType, void* pData, uint32_t dataSize) {
    printf("串口数据回调：句柄[%" PRIx64 "] 内容: ", serialHandle);
    for (uint32_t i = 0; i < dataSize; i++) {
        printf("%02X ", *((char*)pData + i) & 0xFF);
    }
    printf("\n");
}

static int32_t test_serial(uint64_t userID) {
    printf(">>>>>>> 开始透明串口 输入 q 退出\n");
    int ret = -1;
#if 0 // 不需要调用此处配置
    if (0) {
        UNIV_DEV_RS232_PARAM cfg;
        ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_RS232, &cfg, sizeof(cfg));
        printf("获取232[%d] 波特率[%d] 数据位[%d] 停止位[%d] 校验位[%d] 流控[%d] 工作模式[%d]\n", ret, cfg.baudRate, cfg.dataBit, cfg.stopBit, cfg.parity, cfg.flowCtrl, cfg.workMode);
        cfg.workMode = 2;
        ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_RS232, &cfg, sizeof(cfg));
        printf("设置232[%d]\n", ret);
    }
#endif
    uint64_t handle = 0;
    ret = UNIV_DEV_SerialStart(userID, 0, (UNIV_RealDataCallBack)OnSerialData, &handle);
    printf("开启透明通道[%d] 句柄[%" PRIx64 "]\n", ret, handle);
    if (!ret && handle) {
        char ch = 0;
        uint32_t cnt = 0, len = 0;
        char data[1024] = {0};
        char HEX[] = "0123456789ABCDEF";
        while ('q' != (ch = getchar())) {
            if ('\r' == ch || '\n' == ch) {
                len = 0;
                for (uint32_t i = 0; i < cnt - cnt % 2; i += 2) {
                    data[len++] = (strchr(HEX, data[i]) - HEX) * 16 + (strchr(HEX, data[i + 1]) - HEX);
                }
                UNIV_DEV_SerialSend(handle, 1, data, len);
                cnt = 0;
            } else if (strchr(HEX, ch)) {
                data[cnt++] = ch;
            }
        }
        ret = UNIV_DEV_SerialStop(handle);
        printf("关闭透明通道[%d]\n", ret);
    }
    return ret;
}

static int32_t test_control(uint64_t userID) {
    int ret = -1;
    UNIV_CTL_PARAM_I_FRAME cfg = {0, 2};
    ret = UNIV_DEV_RemoteControl(userID, UNIV_CTL_KEY_FRAME, &cfg, sizeof(cfg));
    printf("设置[%d, %d]I帧[%d]\n", cfg.channel, cfg.stream, ret);
    return ret;
}

static void UNIV_CALLBACK OnEventsData(uint64_t eventHandle, uint8_t dataType, void* pData, uint32_t dataSize) {
    EventInfo* event = (EventInfo*)pData;
    char name[100];
    static int cnt = 0;
    if (event->info.len) {
        snprintf(name, sizeof(name), "%04d.json", cnt);
        write_file(name, event->info.ptr, event->info.len);
        printf("事件回调：句柄[%" PRIx64 "] 序号[%d] 信息[%d]\n", eventHandle, cnt, event->info.len);
    }
    if (event->img0.len) {
        snprintf(name, sizeof(name), "%04d_0.jpg", cnt);
        write_file(name, event->img0.ptr, event->img0.len);
        printf("事件回调：句柄[%" PRIx64 "] 序号[%d] 图片[%d]\n", eventHandle, cnt, event->img0.len);
    }
    if (event->img1.len) {
        snprintf(name, sizeof(name), "%04d_1.jpg", cnt);
        write_file(name, event->img1.ptr, event->img1.len);
        printf("事件回调：句柄[%" PRIx64 "] 序号[%d] 图片[%d]\n", eventHandle, cnt, event->img1.len);
    }
    cnt++;
}

static int32_t test_events(uint64_t userID) {
    uint64_t eventHandle;
    int32_t ret = UNIV_DEV_SubEvents(userID, 0, OnEventsData, &eventHandle);
    printf("UNIV_DEV_SubEvents retCode[%d]\n", ret);
    if (!ret) {
        while ('q' != getchar());
        ret = UNIV_DEV_UnSubEvents(eventHandle);
        printf("UNIV_DEV_UnSubEvents retCode[%d]\n", ret);
    }
    return ret;
}

static int32_t test_cfg_camera(uint64_t userID) {
    UNIV_DEV_CAMERA_PARAM cfg = {0};
    cfg.scene = -1; // 获取当前生效的场景
    int32_t ret = UNIV_DEV_GetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
    printf("UNIV_DEV_GetConfig retCode[%d]\n", ret);
    printf("camera scene[%d]\n", cfg.scene);
    ret = UNIV_DEV_SetConfig(userID, UNIV_CFG_CAMERA, &cfg, sizeof(cfg));
    printf("UNIV_DEV_SetConfig retCode[%d]\n", ret);
    return ret;
}

int main(int argc, char const* argv[]) {
    printf("SDK Version [%s]\n", UNIV_SDK_GetVersion());
    if (argc < 4) {
        printf("usage: ./demo {ip} {admin} {passwd}\n");
        return -1;
    }
    int ret = UNIV_SDK_Init();
    UNIV_SDK_SetLogLevel(2);
    printf("SDK Init retCode [%d]\n", ret);
    if (ret) {
        return ret;
    }

    // 用于处理保活失败，设备断开连接
    UNIV_SDK_SetExceptionCallBack(OnException);
    uint64_t userID = 0;

    // 登录
    {
        UNIV_DEV_LOGIN_PARAM dev;
        memset(&dev, 0, sizeof(dev));
        strncpy(dev.ip, argv[1], sizeof(dev.ip));
        dev.port = 80;
        strncpy(dev.username, argv[2], sizeof(dev.username));
        strncpy(dev.password, argv[3], sizeof(dev.password));
        ret = UNIV_DEV_Login(&dev, &userID);
        printf("Login retCode [%d]\n", ret);
        UNIV_DEV_DEVICE_INFO_PARAM cfg = {0};
        if (!UNIV_DEV_GetConfig(userID, UNIV_CFG_DEVICE_INFO, &cfg, sizeof(cfg))) {
            printf("设备名称[%s]\n", cfg.deviceName);
            printf("设备型号[%s]\n", cfg.deviceModel);
            printf("设备序列号[%s]\n", cfg.serialNumber);
            printf("设备版本[%s]\n", cfg.deviceVersion);
            printf("云台版本[%s]\n", cfg.mcuVersion);
            printf("编译日期[%s]\n", cfg.buildTime);
            printf("启动时间[%s]\n", cfg.startTime);
        }
    }
    if (!ret) {
        test_snap(userID);     // 定时抓图
        // test_snapOnce(userID); // 单次抓图
        // test_play(userID);     // 预览
        // test_talk(userID);     // 对讲
        // test_ptz(userID);      // 云台指定PT
        // test_serial(userID);   // 透明串口
        // test_control(userID);  // 强制I帧
        // test_events(userID);
        // test_cfg_camera(userID);
    }
    printf("Logout retCode [%d]\n", UNIV_DEV_Logout(userID));
    UNIV_SDK_Cleanup();
    printf("SDK CleanUp\n");
    return ret;
}
