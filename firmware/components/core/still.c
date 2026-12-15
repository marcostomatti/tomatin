#include "core/still.h"

bool tc_still_mean(const tc_vec3_t *samples, size_t n, float max_dev_g, tc_vec3_t *mean_out) {
    if (samples == NULL || n == 0) {
        return false;
    }
    tc_vec3_t sum = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < n; i++) {
        sum = (tc_vec3_t){sum.x + samples[i].x, sum.y + samples[i].y, sum.z + samples[i].z};
    }
    const tc_vec3_t mean = tc_vec3_scale(sum, 1.0f / (float)n);
    if (mean_out != NULL) {
        *mean_out = mean;
    }
    for (size_t i = 0; i < n; i++) {
        if (tc_vec3_norm(tc_vec3_sub(samples[i], mean)) > max_dev_g) {
            return false;
        }
    }
    return true;
}
