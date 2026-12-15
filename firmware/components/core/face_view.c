#include "core/face_view.h"

/* Faces closer than this to the home face read as the home face itself. */
#define HOME_SAME_DEG 1.0f
#define HALF_TURN_DEG 180.0f
#define FULL_TURN_DEG 360.0f

tc_face_view_t tc_face_view(tc_vec3_t home_gravity, tc_vec3_t face_gravity, const tc_tilt_params_t *p,
                            float visible_max_deg) {
    const float apart = tc_vec3_angle_deg(home_gravity, face_gravity);
    /* p maps a reading to the edge a tilt lowers; content top goes to the
     * raised edge, half a turn away. */
    float rotation = 0.0f;
    if (apart >= HOME_SAME_DEG) {
        rotation = tc_tilt_screen_angle_deg(home_gravity, face_gravity, p) + HALF_TURN_DEG;
        rotation = (rotation >= FULL_TURN_DEG) ? rotation - FULL_TURN_DEG : rotation;
    }
    return (tc_face_view_t){apart <= visible_max_deg, rotation};
}
