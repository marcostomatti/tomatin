#include "core/vec3.h"

#include <math.h>

#define RAD_TO_DEG (180.0f / 3.14159265358979f)

float tc_vec3_dot(tc_vec3_t a, tc_vec3_t b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float tc_vec3_norm(tc_vec3_t v) {
    return sqrtf(tc_vec3_dot(v, v));
}

tc_vec3_t tc_vec3_normalize(tc_vec3_t v) {
    const float n = tc_vec3_norm(v);
    if (n <= 0.0f) {
        return (tc_vec3_t){0.0f, 0.0f, 0.0f};
    }
    return tc_vec3_scale(v, 1.0f / n);
}

tc_vec3_t tc_vec3_sub(tc_vec3_t a, tc_vec3_t b) {
    return (tc_vec3_t){a.x - b.x, a.y - b.y, a.z - b.z};
}

tc_vec3_t tc_vec3_scale(tc_vec3_t v, float k) {
    return (tc_vec3_t){v.x * k, v.y * k, v.z * k};
}

tc_vec3_t tc_vec3_cross(tc_vec3_t a, tc_vec3_t b) {
    return (tc_vec3_t){
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

float tc_vec3_angle_deg(tc_vec3_t a, tc_vec3_t b) {
    const float na = tc_vec3_norm(a);
    const float nb = tc_vec3_norm(b);
    if (na <= 0.0f || nb <= 0.0f) {
        return 180.0f;
    }
    float c = tc_vec3_dot(a, b) / (na * nb);
    c = fmaxf(-1.0f, fminf(1.0f, c)); /* rounding can push |c| past 1 */
    return acosf(c) * RAD_TO_DEG;
}
