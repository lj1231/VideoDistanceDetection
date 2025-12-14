// pipeline_common.c
#include "pipeline_common.h"

PipelineBuffer* create_buffer(int capacity) {
    PipelineBuffer* buffer = (PipelineBuffer*)malloc(sizeof(PipelineBuffer));
    if (!buffer) return NULL;
    
    buffer->frames = (ImageFrame*)malloc(sizeof(ImageFrame) * capacity);
    if (!buffer->frames) {
        free(buffer);
        return NULL;
    }
    
    buffer->capacity = capacity;
    buffer->head = 0;
    buffer->tail = 0;
    buffer->count = 0;
    
    pthread_mutex_init(&buffer->mutex, NULL);
    pthread_cond_init(&buffer->not_empty, NULL);
    pthread_cond_init(&buffer->not_full, NULL);
    
    return buffer;
}

void destroy_buffer(PipelineBuffer* buffer) {
    if (buffer) {
        pthread_mutex_destroy(&buffer->mutex);
        pthread_cond_destroy(&buffer->not_empty);
        pthread_cond_destroy(&buffer->not_full);
        free(buffer->frames);
        free(buffer);
    }
}

int buffer_push(PipelineBuffer* buffer, ImageFrame frame) {
    pthread_mutex_lock(&buffer->mutex);
    
    while (buffer->count >= buffer->capacity) {
        pthread_cond_wait(&buffer->not_full, &buffer->mutex);
    }
    
    buffer->frames[buffer->tail] = frame;
    buffer->tail = (buffer->tail + 1) % buffer->capacity;
    buffer->count++;
    
    pthread_cond_signal(&buffer->not_empty);
    pthread_mutex_unlock(&buffer->mutex);
    
    return 0;
}

int buffer_pop(PipelineBuffer* buffer, ImageFrame* frame) {
    pthread_mutex_lock(&buffer->mutex);
    
    while (buffer->count <= 0) {
        pthread_cond_wait(&buffer->not_empty, &buffer->mutex);
    }
    
    *frame = buffer->frames[buffer->head];
    buffer->head = (buffer->head + 1) % buffer->capacity;
    buffer->count--;
    
    pthread_cond_signal(&buffer->not_full);
    pthread_mutex_unlock(&buffer->mutex);
    
    return 0;
}

int buffer_is_empty(PipelineBuffer* buffer) {
    return buffer->count == 0;
}

int buffer_is_full(PipelineBuffer* buffer) {
    return buffer->count >= buffer->capacity;
}