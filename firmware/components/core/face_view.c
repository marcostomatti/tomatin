#include "core/face_view.h"

/* Faces closer than this to the home face read as the home face itself. */
#define HOME_SAME_DEG 1.0f

tc_face_view_t tc_face_view(tc_vec3_t home_gravity, tc_vec3_t face_gravity, const tc_tilt_params_t *p,
                            float visible_max_deg) {
    const float apart = tc_vec3_angle_deg(home_gravity, face_gravity);
    const float rotation = (apart < HOME_SAME_DEG)
                               ? 0.0f
                               : tc_tilt_screen_angle_deg(home_gravity, face_gravity, p);
    return (tc_face_view_t){apart <= visible_max_deg, rotation};
}
