#pragma once
/* 3-D vectors for accelerometer readings, in g. Pure value functions. */

typedef struct {
    float x, y, z;
} tc_vec3_t;

float tc_vec3_dot(tc_vec3_t a, tc_vec3_t b);
float tc_vec3_norm(tc_vec3_t v);
/* Unit vector in the same direction; the zero vector stays zero. */
tc_vec3_t tc_vec3_normalize(tc_vec3_t v);
tc_vec3_t tc_vec3_sub(tc_vec3_t a, tc_vec3_t b);
tc_vec3_t tc_vec3_scale(tc_vec3_t v, float k);
tc_vec3_t tc_vec3_cross(tc_vec3_t a, tc_vec3_t b);
/* Angle between two vectors in degrees, 0..180; 180 when either is zero. */
float tc_vec3_angle_deg(tc_vec3_t a, tc_vec3_t b);
