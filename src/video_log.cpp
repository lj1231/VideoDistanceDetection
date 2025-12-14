
#include "video_log.h"
// #include <log.h>

static LogLevel g_log_level = LOG_LEVEL_INFO;


// 日志函数
void video_set_log_level(LogLevel level)
{
    g_log_level = level;
    // av_log_set_level(level == LOG_LEVEL_DEBUG ? AV_LOG_DEBUG : level == LOG_LEVEL_INFO ? AV_LOG_INFO
    //                                                        : level == LOG_LEVEL_WARN   ? AV_LOG_WARNING
    //                                                                                    : AV_LOG_ERROR);
}

void video_log(LogLevel level, const char *format, ...)
{
    if (level > g_log_level)
    {
        return;
    }

    const char *level_str = "DEBUG";
    if (level == LOG_LEVEL_ERROR)
        level_str = "ERROR";
    else if (level == LOG_LEVEL_WARN)
        level_str = "WARN";
    else if (level == LOG_LEVEL_INFO)
        level_str = "INFO";

    va_list args;
    va_start(args, format);

    fprintf(level == LOG_LEVEL_ERROR ? stderr : stdout, "[%s] ", level_str);
    vfprintf(level == LOG_LEVEL_ERROR ? stderr : stdout, format, args);
    fprintf(level == LOG_LEVEL_ERROR ? stderr : stdout, "\n");

    va_end(args);
}