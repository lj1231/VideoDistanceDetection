// test_camera.cpp

#include <stdio.h>
#include <time.h>  // 用于生成时间戳文件名
#include <unistd.h>
#include <iostream>
#include <string>
#include <vector>

#include <20160906/inc/common/IPCNetSDK.h>
// #include <20160906/inc/inf_cgi_include/NET_CGI.h>
// #include <20160906/inc/inf_search_include/SearchDevice.h>
#include "curl.h"
#include "libxml/parser.h"
#include "libxml/xmlmemory.h"

#define AUDIO_REQUEST 4
#define VIDEO_REQUEST 6

FILE* pfile = NULL;
bool bFrameSaved = false;  // 标记是否已保存一帧

void RealPlayHandleFrameGetNew1(int32_t lRealHandle, int iDataType, BYTE cFrameType, BYTE cFrameRate, BYTE* pFrameBuf, unsigned int iFrameSize, uint32_t lTimeStamp, void* pUser) {
    if (iDataType == AUDIO_REQUEST) {
        printf("lRealHandle: %d get audio data length: %d frameType: %d\n", lRealHandle, iFrameSize, cFrameType);
        fwrite(pFrameBuf, iFrameSize, 1, pfile);
    } else if (iDataType == VIDEO_REQUEST) {
        printf("lRealHandle: %d get video data length: %d frameType: %d frameRate: %d timeStamp: %ld\n", lRealHandle, iFrameSize, cFrameType, cFrameRate, lTimeStamp);
        // fwrite(pFrameBuf, iFrameSize, 1, pfile);

        time_t now = time(NULL);
        struct tm* t = localtime(&now);
        char filename[256];
        snprintf(filename, sizeof(filename), "image_%04d%02d%02d_%02d%02d%02d.jpg",
                 t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                 t->tm_hour, t->tm_min, t->tm_sec);

        FILE* imageFile = fopen(filename, "wb");
        if (imageFile) {
            // 直接写入MJPEG数据（已经是JPEG格式）
            fwrite(pFrameBuf, iFrameSize, 1, imageFile);
            fclose(imageFile);
            printf("成功保存单张JPEG图像: %s, 大小: %d 字节\n", filename, iFrameSize);
            bFrameSaved = true;  // 标记已保存一帧
        } else {
            printf("创建图像文件失败\n");
        }
    }
}

int main() {
    int i;
    long lLastErr;
    const char* pDevIP = "192.168.1.18";
    const unsigned int iDevPort = 90;
    const char* pszName = "admin";
    const char* pszPassword = "";

    pfile = fopen("./video.mp4", "wb");

    if (!NET_IPC_Init()) {
        printf("    初始化网络库失败！\n");
        system("pause");
        return -1;
    }
    printf("    初始化网络库成功！\n");

    long lLoginID = NET_IPC_Login(pDevIP, iDevPort, pszName, pszPassword);  // 调用库中接口前必须登录
    if (lLoginID == -1) {
        lLastErr = NET_IPC_GetLastError();  // 获取全局错误码
        printf("Login fails! err:%0x\n", lLastErr);
        exit(1);
    }

    int format, iRet;
    MD_Scope_Info scope;
    // memset(&scope, 0, sizeof(scope));

    iRet = NET_IPC_GetMDScope(lLoginID, 90, &format, &scope);
    if (!iRet) {
        printf("__NET_IPC_GetMDScope failure__\n");
    } else {
        printf("format = %d\n", format);
        for (i = 0; i < 18; i++) {
            printf("dwMotionScope[%d] = 0x%x\n", i, scope.dwMotionScope[i]);
            scope.dwMotionScope[i] = 15;
        }
    }

    iRet = NET_IPC_SetMDScope(lLoginID, 90, &scope);
    if (!iRet) {
        printf("__NET_IPC_SetMDScope failure__\n");
    } else {
        printf("__NET_IPC_SetMDScope success\n");
    }

    /*只获取主码流:iAVType = DATA_VIDEO，只获取音频流:iAVType = DATA_AUDIO
       同时获取视频流和音频流:iAVType = DATA_AV*/
    S_REALPLAY_INFO sRealPlayInfo;
    sRealPlayInfo.iChannel = 0;
    sRealPlayInfo.iAVType = DATA_VIDEO;
    // sRealPlayInfo.iEncodeType = VIDEO_H264_MAJOR;
    sRealPlayInfo.iEncodeType = VIDEO_MJPEG;

    long lRealHandleMain = NET_IPC_StartRealPlay(lLoginID, 90, &sRealPlayInfo, RealPlayHandleFrameGetNew1, NULL);
    if (!lRealHandleMain) {
        printf("NET_IPC_StartRealPlay failure.\n");
        exit(1);
    }

    if (!lRealHandleMain) {
        printf("NET_IPC_StartRealPlay failure.\n");
        exit(1);
    }

    sleep(5);

    NET_IPC_StopRealPlay(lRealHandleMain);

    NET_IPC_Logout(lLoginID);

    // 清理网络库
    if (!NET_IPC_Cleanup()) {
        printf("清理网络库失败！\n");
        return -1;
    }

    return 0;
}