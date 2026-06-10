#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#define MAX_WINDOW 32
#define ANOMALY_Z_THRESHOLD 2.5

typedef struct {
    float bpm_values[MAX_WINDOW];
    int size;
} BpmWindow;

static float mean(const float* values, int size) {
    if (size == 0) {
        return 0.0f;
    }
    float total = 0.0f;
    for (int i = 0; i < size; ++i) {
        total += values[i];
    }
    return total / size;
}

static float stddev(const float* values, int size, float avg) {
    if (size < 2) {
        return 0.0f;
    }
    float total = 0.0f;
    for (int i = 0; i < size; ++i) {
        float delta = values[i] - avg;
        total += delta * delta;
    }
    return sqrtf(total / (size - 1));
}

void bpm_window_init(BpmWindow* window) {
    window->size = 0;
}

void bpm_window_push(BpmWindow* window, float bpm) {
    if (window->size < MAX_WINDOW) {
        window->bpm_values[window->size++] = bpm;
        return;
    }

    for (int i = 1; i < MAX_WINDOW; ++i) {
        window->bpm_values[i - 1] = window->bpm_values[i];
    }
    window->bpm_values[MAX_WINDOW - 1] = bpm;
}

bool bpm_is_anomalous(const BpmWindow* window, float current_bpm) {
    if (window->size < 8) {
        return false;
    }

    float avg = mean(window->bpm_values, window->size);
    float sd = stddev(window->bpm_values, window->size, avg);
    if (sd <= 0.001f) {
        return fabsf(current_bpm - avg) > 12.0f;
    }

    float z_score = fabsf(current_bpm - avg) / sd;
    return z_score > ANOMALY_Z_THRESHOLD;
}
