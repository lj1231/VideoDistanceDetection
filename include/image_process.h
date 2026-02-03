#ifndef OPENCV_WRAPPER_H
#define OPENCV_WRAPPER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "pipeline_common.h"
#include "video_net_process.h"


void process_image_c(const char* filename);

void process_image_frame(VideoProcessContext* ctx, ImageFrame* frame);

int process_image_frame_distance(VideoProcessContext* ctx, 
                                ImageFrame* frame, 
                                double *x, 
                                double *y, 
                                double *z,
                                int *count);

void process_image_frame_uni(VideoProcessContext* ctx, ImageFrame* frame, double *distance);


#ifdef __cplusplus
}
#endif

#endif