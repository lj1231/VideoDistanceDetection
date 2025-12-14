// format_converter.h
#ifndef FORMAT_CONVERTER_H
#define FORMAT_CONVERTER_H

#include "video_common.h"
// #include "video_log.h"


#ifdef __cplusplus
extern "C" {
#endif


#include <libavformat/avformat.h>
#include <libavutil/time.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/avutil.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixfmt.h>
#include <libavutil/rational.h>


typedef struct FormatConverter FormatConverter;

/**
 * 创建格式转换器
 * @param src_width 源宽度
 * @param src_height 源高度  
 * @param src_format 源像素格式
 * @param dst_width 目标宽度
 * @param dst_height 目标高度
 * @param dst_format 目标像素格式
 * @return 转换器句柄，失败返回NULL
 */
FormatConverter* format_converter_create(int src_width, int src_height, int src_format,
                                        int dst_width, int dst_height, int dst_format);

/**
 * 转换视频帧
 * @param converter 转换器句柄
 * @param src_frame 源帧
 * @param dst_frame 目标帧（由函数分配）
 * @return 成功返回VIDEO_SUCCESS
 */
VideoResult format_converter_convert(FormatConverter* converter, 
                                   AVFrame* src_frame, AVFrame** dst_frame);

/**
 * 销毁转换器
 * @param converter 转换器句柄
 */
void format_converter_destroy(FormatConverter* converter);

/**
 * 获取目标格式信息
 */
int format_converter_get_dst_width(FormatConverter* converter);
int format_converter_get_dst_height(FormatConverter* converter);
int format_converter_get_dst_format(FormatConverter* converter);


#ifdef __cplusplus
}
#endif


#endif