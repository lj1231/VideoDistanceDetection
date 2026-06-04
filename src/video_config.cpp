#include "video_config.h"
#include <libavutil/pixfmt.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/**
 * @brief 去掉字符串首尾空白字符（原地修改）
 */
static char *trim(char *str)
{
    char *end;

    if (!str)
        return str;

    /* 去掉头部空白 */
    while (*str && isspace((unsigned char)*str))
    {
        str++;
    }

    if (*str == '\0')
    {
        return str;
    }

    /* 去掉尾部空白 */
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end))
    {
        end--;
    }
    *(end + 1) = '\0';

    return str;
}

CameraParamsConfig camera_params_config_load(const char *file_path)
{
    CameraParamsConfig cfg;
    FILE *fp = NULL;
    char line[512];
    char *key = NULL;
    char *value = NULL;
    char *colon = NULL;

    memset(&cfg, 0, sizeof(cfg));

    if (!file_path)
    {
        fprintf(stderr, "[camera_config] file_path is NULL\n");
        return cfg;
    }

    fp = fopen(file_path, "r");
    if (!fp)
    {
        fprintf(stderr, "[camera_config] failed to open: %s\n", file_path);
        return cfg;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        key = trim(line);

        /* 跳过空行和注释行 */
        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        /* 找到冒号分隔符 */
        colon = strchr(key, ':');
        if (!colon)
        {
            continue;
        }

        /* 分割 key / value */
        *colon = '\0';
        value = colon + 1;

        key = trim(key);
        value = trim(value);

        /* 填充结构体 */
        if (strcmp(key, "ip") == 0)
        {
            strncpy(cfg.ip, value, sizeof(cfg.ip) - 1);
        }
        else if (strcmp(key, "username") == 0)
        {
            strncpy(cfg.username, value, sizeof(cfg.username) - 1);
        }
        else if (strcmp(key, "password") == 0)
        {
            strncpy(cfg.password, value, sizeof(cfg.password) - 1);
        }
        else if (strcmp(key, "port") == 0)
        {
            cfg.port = (unsigned int)strtoul(value, NULL, 10);
        }
        else
        {
            fprintf(stderr, "[camera_config] unknown key: %s\n", key);
        }
    }

    fclose(fp);

    return cfg;
}

VideoParamsConfig video_params_config_load(const char *file_path)
{
    VideoParamsConfig cfg;
    FILE *fp = NULL;
    char line[512];
    char *key = NULL;
    char *value = NULL;
    char *colon = NULL;

    memset(&cfg, 0, sizeof(cfg));

    if (!file_path)
    {
        fprintf(stderr, "[video_config] file_path is NULL");
        return cfg;
    }

    fp = fopen(file_path, "r");
    if (!fp)
    {
        fprintf(stderr, "[video_config] failed to open: %s", file_path);
        return cfg;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        key = trim(line);

        /* 跳过空行和注释 */
        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        colon = strchr(key, ':');
        if (!colon)
        {
            continue;
        }

        *colon = '\0';
        value = colon + 1;
        key = trim(key);
        value = trim(value);

        if (strcmp(key, "stream") == 0)
        {
            cfg.stream = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "streamType") == 0)
        {
            cfg.streamType = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "videoEncType") == 0)
        {
            cfg.videoEncType = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "videoEncH264Complexity") == 0)
        {
            cfg.videoEncH264Complexity = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "enableSvc") == 0)
        {
            cfg.enableSvc = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "videoEncH265Complexity") == 0)
        {
            cfg.videoEncH265Complexity = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "width") == 0)
        {
            cfg.width = (uint32_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "height") == 0)
        {
            cfg.height = (uint32_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "videoFrameRate") == 0)
        {
            cfg.videoFrameRate = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "intervalFrameI") == 0)
        {
            cfg.intervalFrameI = (uint16_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "videoBitrate") == 0)
        {
            cfg.videoBitrate = (uint16_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "bitrateType") == 0)
        {
            cfg.bitrateType = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "picQuality") == 0)
        {
            cfg.picQuality = (uint8_t)strtoul(value, NULL, 10);
        }
        else if (strcmp(key, "streamSmooth") == 0)
        {
            cfg.streamSmooth = (uint8_t)strtoul(value, NULL, 10);
        }
        else
        {
            fprintf(stderr, "[video_config] unknown key: %s", key);
        }
    }

    fclose(fp);
    return cfg;
}

DecoderParamsConfig decoder_params_config_load(const char *file_path)
{
    DecoderParamsConfig cfg;
    FILE *fp = NULL;
    char line[512];
    char *key = NULL;
    char *value = NULL;
    char *colon = NULL;

    memset(&cfg, 0, sizeof(cfg));

    if (!file_path)
    {
        fprintf(stderr, "[decoder_config] file_path is NULL");
        return cfg;
    }

    fp = fopen(file_path, "r");
    if (!fp)
    {
        fprintf(stderr, "[decoder_config] failed to open: %s", file_path);
        return cfg;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        key = trim(line);

        /* 跳过空行和注释行 */
        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        colon = strchr(key, ':');
        if (!colon)
        {
            continue;
        }

        *colon = '\0';
        value = colon + 1;
        key = trim(key);
        value = trim(value);

        if (strcmp(key, "decoder_name") == 0)
        {
            strncpy(cfg.decoder_name, value, sizeof(cfg.decoder_name) - 1);
            cfg.decoder_name[sizeof(cfg.decoder_name) - 1] = '\0';
        }
        else if (strcmp(key, "width") == 0)
        {
            cfg.width = (int)strtol(value, NULL, 10);
        }
        else if (strcmp(key, "height") == 0)
        {
            cfg.height = (int)strtol(value, NULL, 10);
        }
        else
        {
            fprintf(stderr, "[decoder_config] unknown key: %s", key);
        }
    }

    fclose(fp);
    return cfg;
}

EncoderParamsConfig encoder_params_config_load(const char *file_path)
{
    EncoderParamsConfig cfg;
    FILE *fp = NULL;
    char line[512];
    char *key = NULL;
    char *value = NULL;
    char *colon = NULL;

    memset(&cfg, 0, sizeof(cfg));

    if (!file_path)
    {
        fprintf(stderr, "[encoder_config] file_path is NULL");
        return cfg;
    }

    fp = fopen(file_path, "r");
    if (!fp)
    {
        fprintf(stderr, "[encoder_config] failed to open: %s", file_path);
        return cfg;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        key = line;

        /* 跳过空行和注释 */
        while (*key && isspace((unsigned char)*key))
            key++;
        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        /* 去除行尾换行 */
        char *end = key + strlen(key) - 1;
        while (end > key && isspace((unsigned char)*end))
        {
            *end-- = '\0';
        }

        colon = strchr(key, ':');
        if (!colon)
        {
            continue;
        }

        /*
         * url 字段值中含有 ':' (rtmp://...)
         * 只切第一个 ':' 即可，value 保留完整
         */
        *colon = '\0';
        value = colon + 1;

        /* trim key */
        end = key + strlen(key) - 1;
        while (end > key && isspace((unsigned char)*end))
        {
            *end-- = '\0';
        }

        /* trim value 左侧空格 */
        while (*value && isspace((unsigned char)*value))
            value++;

        if (strcmp(key, "encoder_name") == 0)
        {
            strncpy(cfg.encoder_name, value, sizeof(cfg.encoder_name) - 1);
            cfg.encoder_name[sizeof(cfg.encoder_name) - 1] = '\0';
        }
        else if (strcmp(key, "url") == 0)
        {
            strncpy(cfg.url, value, sizeof(cfg.url) - 1);
            cfg.url[sizeof(cfg.url) - 1] = '\0';
        }
        else if (strcmp(key, "width") == 0)
        {
            cfg.width = (int)strtol(value, NULL, 10);
        }
        else if (strcmp(key, "height") == 0)
        {
            cfg.height = (int)strtol(value, NULL, 10);
        }
        else if (strcmp(key, "bit_rate") == 0)
        {
            cfg.bit_rate = (int)strtol(value, NULL, 10);
        }
        else if (strcmp(key, "frame_rate") == 0)
        {
            cfg.frame_rate = (int)strtol(value, NULL, 10);
        }
        else
        {
            fprintf(stderr, "[encoder_config] unknown key: %s\n", key);
        }
    }

    fclose(fp);
    return cfg;
}

DetectParamsConfig detect_params_config_load(const char *file_path)
{
    DetectParamsConfig cfg;
    FILE *fp = NULL;
    char line[512];
    char *key = NULL;
    char *value = NULL;
    char *colon = NULL;
    char *end = NULL;

    memset(&cfg, 0, sizeof(cfg));

    if (!file_path)
    {
        fprintf(stderr, "[detect_config] file_path is NULL\n");
        return cfg;
    }

    fp = fopen(file_path, "r");
    if (!fp)
    {
        fprintf(stderr, "[detect_config] failed to open: %s", file_path);
        return cfg;
    }

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        key = line;

        /* 跳过行首空格 */
        while (*key && isspace((unsigned char)*key))
            key++;

        /* 跳过空行和注释 */
        if (*key == '\0' || *key == '#')
        {
            continue;
        }

        /* 去除行尾空白 */
        end = key + strlen(key) - 1;
        while (end > key && isspace((unsigned char)*end))
        {
            *end-- = '\0';
        }

        /* 找第一个 ':' */
        colon = strchr(key, ':');
        if (!colon)
        {
            continue;
        }

        *colon = '\0';
        value = colon + 1;

        /* trim key 右侧 */
        end = key + strlen(key) - 1;
        while (end > key && isspace((unsigned char)*end))
        {
            *end-- = '\0';
        }

        /* trim value 左侧 */
        while (*value && isspace((unsigned char)*value))
            value++;

        /* ---- 相机内参 ---- */
        if (strcmp(key, "fx") == 0)
        {
            cfg.fx = strtod(value, NULL);
        }
        else if (strcmp(key, "fy") == 0)
        {
            cfg.fy = strtod(value, NULL);
        }
        else if (strcmp(key, "cx") == 0)
        {
            cfg.cx = strtod(value, NULL);
        }
        else if (strcmp(key, "cy") == 0)
        {
            cfg.cy = strtod(value, NULL);

            /* ---- 畸变参数 ---- */
        }
        else if (strcmp(key, "k1") == 0)
        {
            cfg.k1 = strtod(value, NULL);
        }
        else if (strcmp(key, "k2") == 0)
        {
            cfg.k2 = strtod(value, NULL);
        }
        else if (strcmp(key, "p1") == 0)
        {
            cfg.p1 = strtod(value, NULL);
        }
        else if (strcmp(key, "p2") == 0)
        {
            cfg.p2 = strtod(value, NULL);
        }
        else if (strcmp(key, "k3") == 0)
        {
            cfg.k3 = strtod(value, NULL);

            /* ---- 检测参数 ---- */
        }
        else if (strcmp(key, "min_axis_length") == 0)
        {
            cfg.min_axis_length = strtod(value, NULL);
        }
        else if (strcmp(key, "max_axis_length") == 0)
        {
            cfg.max_axis_length = strtod(value, NULL);
        }
        else if (strcmp(key, "min_axis_ratio") == 0)
        {
            cfg.min_axis_ratio = strtod(value, NULL);
        }
        else if (strcmp(key, "fit_error_thresh") == 0)
        {
            cfg.fit_error_thresh = strtod(value, NULL);
        }
        else if (strcmp(key, "min_contour_points") == 0)
        {
            cfg.min_contour_points = strtod(value, NULL);
        }
        else if (strcmp(key, "marker_radius") == 0)
        {
            cfg.marker_radius = strtod(value, NULL);
        }
        else if (strcmp(key, "check_coding_dot") == 0)
        {
            cfg.check_coding_dot = (int)strtol(value, NULL, 10);
        }
        else if (strcmp(key, "canny_low_thresh") == 0)
        {
            cfg.canny_low_thresh = strtod(value, NULL);
        }
        else if (strcmp(key, "canny_high_thresh") == 0)
        {
            cfg.canny_high_thresh = strtod(value, NULL);
        }
        else
        {
            fprintf(stderr, "[detect_config] unknown key: %s\n", key);
        }
    }

    fclose(fp);
    return cfg;
}
