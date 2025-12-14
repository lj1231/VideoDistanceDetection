#include <stdio.h>
#include <stdlib.h>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
}

#include "stream_publisher.h"

typedef struct
{
    AVCodecContext *ctx;
    const char *name;
} Encoder;


// 最小化的编码器创建和打开
Encoder *create_and_open_encoder(const char *encoder_name)
{
    printf("=== 尝试打开编码器: %s ===\n", encoder_name);

    // 1. 查找编码器
    const AVCodec *codec = avcodec_find_encoder_by_name(encoder_name);
    if (!codec)
    {
        printf("编码器未找到\n");
        return NULL;
    }
    printf("✓ 找到编码器: %s\n", codec->name);

    // 2. 分配编码器上下文
    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    if (!ctx)
    {
        printf("无法分配编码器上下文\n");
        return NULL;
    }
    printf("✓ 上下文分配成功\n");

    // 3. 设置最小参数集
    ctx->width = 2592; // 小分辨率，降低复杂度
    ctx->height = 1944;
    ctx->time_base = (AVRational){1, 25}; // 25 fps
    ctx->framerate = (AVRational){25, 1};
    ctx->pix_fmt = AV_PIX_FMT_YUV420P;
    ctx->bit_rate = 400000; // 低码率

    // 4. 对于某些编码器需要额外设置
    if (strcmp(encoder_name, "libx264") == 0)
    {
        // libx264 需要这些设置
        ctx->gop_size = 10;
        ctx->max_b_frames = 1;
        av_opt_set(ctx->priv_data, "preset", "ultrafast", 0);
        av_opt_set(ctx->priv_data, "tune", "fastdecode", 0);
    }
    else if (strcmp(encoder_name, "mpeg4") == 0)
    {
        // MPEG-4 设置
        ctx->gop_size = 12;
        ctx->max_b_frames = 1;
    }
    else
    {
        // 其他编码器的通用设置
        ctx->gop_size = 10;
        ctx->max_b_frames = 0; // 禁用 B 帧提高兼容性
    }

    printf("参数设置完成:\n");
    printf("  分辨率: %dx%d\n", ctx->width, ctx->height);
    printf("  帧率: %d/%d\n", ctx->framerate.num, ctx->framerate.den);
    printf("  像素格式: %d\n", ctx->pix_fmt);

    // 5. 打开编码器
    int ret = avcodec_open2(ctx, codec, NULL);
    if (ret < 0)
    {
        char error_buf[256];
        av_strerror(ret, error_buf, sizeof(error_buf));
        printf("✗ 打开编码器失败: %s\n", error_buf);
        avcodec_free_context(&ctx);
        return NULL;
    }

    printf("✓ 编码器打开成功！\n\n");

    // 返回编码器对象
    Encoder *encoder = (Encoder *)malloc(sizeof(Encoder));
    encoder->ctx = ctx;
    encoder->name = encoder_name;
    return encoder;
}

// 安全关闭编码器
void close_encoder(Encoder *encoder)
{
    if (encoder && encoder->ctx)
    {
        printf("关闭编码器: %s\n", encoder->name);
        avcodec_free_context(&encoder->ctx);
        free(encoder);
        printf("编码器已关闭\n");
    }
}

// 测试单个编码器
void test_single_encoder(const char *encoder_name)
{
    Encoder *encoder = create_and_open_encoder(encoder_name);
    if (encoder)
    {
        // 成功打开，显示一些信息
        printf("编码器 %s 工作正常\n", encoder->name);
        printf("  实际参数:\n");
        printf("    宽度: %d\n", encoder->ctx->width);
        printf("    高度: %d\n", encoder->ctx->height);
        printf("    时间基准: %d/%d\n",
               encoder->ctx->time_base.num,
               encoder->ctx->time_base.den);

        close_encoder(encoder);
    }
    else
    {
        printf("编码器 %s 测试失败\n\n", encoder_name);
    }
}

int main()
{
    printf("=== 最小编码器测试程序 ===\n\n");

    AVDictionary *options = NULL;

    char timeout_str[32];
    // snprintf(timeout_str, sizeof(timeout_str), "%d", ctx->config.timeout);
    av_dict_set(&options, "timeout", timeout_str, 0);
    av_dict_set(&options, "rw_timeout", timeout_str, 0);

    // 只测试最稳定的编码器
    const char *stable_encoders[] = {
        "libx264", // 最稳定的 H.264 编码器
        "mpeg4",   // 基础 MPEG-4 编码器
        // "libx265",   // 注释掉，可能有问题
        NULL};

    for (int i = 0; stable_encoders[i] != NULL; i++)
    {
        test_single_encoder(stable_encoders[i]);
    }

    printf("=== 测试完成 ===\n");
    return 0;
}