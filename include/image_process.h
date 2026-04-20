#ifndef OPENCV_WRAPPER_H
#define OPENCV_WRAPPER_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "pipeline_common.h"
#include "video_net_process.h"

    int process_image_frame_distance(VideoProcessContext *ctx,
                                     ImageFrame *frame,
                                     double *x,
                                     double *y,
                                     double *z,
                                     volatile int *count);

#ifdef __cplusplus
}
#endif

#endif