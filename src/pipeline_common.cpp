// pipeline_common.cpp
#include "pipeline_common.h"

PipelineBuffer* create_buffer(int capacity)
{
    if (capacity <= 0)
    {
        capacity = 1;
    }

    PipelineBuffer* buffer = (PipelineBuffer*)malloc(sizeof(PipelineBuffer));
    if (!buffer) return NULL;

    buffer->frames = (ImageFrame*)calloc(capacity, sizeof(ImageFrame));
    if (!buffer->frames)
    {
        free(buffer);
        return NULL;
    }

    buffer->capacity = capacity;
    buffer->head = 0;
    buffer->tail = 0;
    buffer->count = 0;
    buffer->abort_request = 0;

    pthread_mutex_init(&buffer->mutex, NULL);
    pthread_cond_init(&buffer->not_empty, NULL);
    pthread_cond_init(&buffer->not_full, NULL);

    return buffer;
}

void image_frame_release(ImageFrame* frame)
{
    if (!frame)
    {
        return;
    }

    if (frame->avframe)
    {
        av_frame_free(&frame->avframe);
    }

    if (frame->data)
    {
        free(frame->data);
        frame->data = NULL;
    }

    if (frame->packets)
    {
        for (int i = 0; i < frame->packet_count; ++i)
        {
            if (frame->packets[i])
            {
                av_packet_free(&frame->packets[i]);
            }
        }
        free(frame->packets);
        frame->packets = NULL;
        frame->packet_count = 0;
    }

    frame->size = 0;
}

void destroy_buffer(PipelineBuffer* buffer)
{
    if (!buffer)
    {
        return;
    }

    pthread_mutex_lock(&buffer->mutex);
    for (int i = 0; i < buffer->capacity; ++i)
    {
        image_frame_release(&buffer->frames[i]);
    }
    buffer->count = 0;
    pthread_mutex_unlock(&buffer->mutex);

    pthread_mutex_destroy(&buffer->mutex);
    pthread_cond_destroy(&buffer->not_empty);
    pthread_cond_destroy(&buffer->not_full);
    free(buffer->frames);
    free(buffer);
}

int buffer_push(PipelineBuffer* buffer, ImageFrame frame)
{
    if (!buffer)
    {
        image_frame_release(&frame);
        return -1;
    }

    pthread_mutex_lock(&buffer->mutex);

    while (!buffer->abort_request && buffer->count >= buffer->capacity)
    {
        pthread_cond_wait(&buffer->not_full, &buffer->mutex);
    }

    if (buffer->abort_request)
    {
        pthread_mutex_unlock(&buffer->mutex);
        image_frame_release(&frame);
        return -1;
    }

    buffer->frames[buffer->tail] = frame;
    buffer->tail = (buffer->tail + 1) % buffer->capacity;
    buffer->count++;

    pthread_cond_signal(&buffer->not_empty);
    pthread_mutex_unlock(&buffer->mutex);

    return 0;
}

int buffer_pop(PipelineBuffer* buffer, ImageFrame* frame)
{
    if (!buffer || !frame)
    {
        return -1;
    }

    pthread_mutex_lock(&buffer->mutex);

    while (!buffer->abort_request && buffer->count <= 0)
    {
        pthread_cond_wait(&buffer->not_empty, &buffer->mutex);
    }

    if (buffer->abort_request && buffer->count <= 0)
    {
        pthread_mutex_unlock(&buffer->mutex);
        return -1;
    }

    *frame = buffer->frames[buffer->head];
    memset(&buffer->frames[buffer->head], 0, sizeof(ImageFrame));
    buffer->head = (buffer->head + 1) % buffer->capacity;
    buffer->count--;

    pthread_cond_signal(&buffer->not_full);
    pthread_mutex_unlock(&buffer->mutex);

    return 0;
}

int buffer_try_push(PipelineBuffer* buffer, ImageFrame frame)
{
    if (!buffer)
    {
        image_frame_release(&frame);
        return -1;
    }

    pthread_mutex_lock(&buffer->mutex);

    if (buffer->abort_request || buffer->count >= buffer->capacity)
    {
        pthread_mutex_unlock(&buffer->mutex);
        return -1;
    }

    buffer->frames[buffer->tail] = frame;
    buffer->tail = (buffer->tail + 1) % buffer->capacity;
    buffer->count++;

    pthread_cond_signal(&buffer->not_empty);
    pthread_mutex_unlock(&buffer->mutex);

    return 0;
}

int buffer_try_pop(PipelineBuffer* buffer, ImageFrame* frame)
{
    if (!buffer || !frame)
    {
        return -1;
    }

    pthread_mutex_lock(&buffer->mutex);

    if (buffer->count <= 0)
    {
        pthread_mutex_unlock(&buffer->mutex);
        return -1;
    }

    *frame = buffer->frames[buffer->head];
    memset(&buffer->frames[buffer->head], 0, sizeof(ImageFrame));
    buffer->head = (buffer->head + 1) % buffer->capacity;
    buffer->count--;

    pthread_cond_signal(&buffer->not_full);
    pthread_mutex_unlock(&buffer->mutex);

    return 0;
}

void buffer_abort(PipelineBuffer* buffer)
{
    if (!buffer)
    {
        return;
    }

    pthread_mutex_lock(&buffer->mutex);
    buffer->abort_request = 1;
    pthread_cond_broadcast(&buffer->not_empty);
    pthread_cond_broadcast(&buffer->not_full);
    pthread_mutex_unlock(&buffer->mutex);
}

void buffer_clear_abort(PipelineBuffer* buffer)
{
    if (!buffer)
    {
        return;
    }

    pthread_mutex_lock(&buffer->mutex);
    buffer->abort_request = 0;
    pthread_mutex_unlock(&buffer->mutex);
}

int buffer_is_empty(PipelineBuffer* buffer)
{
    if (!buffer) return 1;
    pthread_mutex_lock(&buffer->mutex);
    int ret = (buffer->count == 0);
    pthread_mutex_unlock(&buffer->mutex);
    return ret;
}

int buffer_is_full(PipelineBuffer* buffer)
{
    if (!buffer) return 0;
    pthread_mutex_lock(&buffer->mutex);
    int ret = (buffer->count >= buffer->capacity);
    pthread_mutex_unlock(&buffer->mutex);
    return ret;
}

int buffer_get_count(PipelineBuffer* buffer)
{
    if (!buffer) return 0;
    pthread_mutex_lock(&buffer->mutex);
    int ret = buffer->count;
    pthread_mutex_unlock(&buffer->mutex);
    return ret;
}
