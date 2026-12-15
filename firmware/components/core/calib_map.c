#include "core/calib_map.h"

#include <string.h>

static const tc_calib_record_t *find_record(const char *id, const tc_calib_record_t *records,
                                            size_t record_count) {
    for (size_t i = 0; i < record_count; i++) {
        if (strncmp(records[i].id, id, TC_FACE_ID_LEN) == 0) {
            return &records[i];
        }
    }
    return NULL;
}

bool tc_calib_map(const char (*face_ids)[TC_FACE_ID_LEN], size_t face_count,
                  const tc_calib_record_t *records, size_t record_count,
                  tc_face_calib_t *out, size_t *missing_index) {
    if (face_count > TC_MAX_FACES) {
        *missing_index = TC_MAX_FACES;
        return false;
    }
    tc_face_calib_t mapped = {0};
    for (size_t i = 0; i < face_count; i++) {
        const tc_calib_record_t *rec = find_record(face_ids[i], records, record_count);
        if (rec == NULL) {
            *missing_index = i;
            return false;
        }
        mapped.gravity[i] = tc_vec3_normalize(rec->gravity);
    }
    mapped.count = (int)face_count;
    *out = mapped;
    return true;
}

static bool in_ids(const char *id, const char (*face_ids)[TC_FACE_ID_LEN], size_t face_count) {
    for (size_t i = 0; i < face_count; i++) {
        if (strncmp(face_ids[i], id, TC_FACE_ID_LEN) == 0) {
            return true;
        }
    }
    return false;
}

size_t tc_calib_merge(tc_calib_record_t *records, size_t count, const char (*face_ids)[TC_FACE_ID_LEN],
                      size_t face_count, const char *id, tc_vec3_t gravity) {
    size_t kept = 0;
    for (size_t i = 0; i < count; i++) {
        if (in_ids(records[i].id, face_ids, face_count) && strncmp(records[i].id, id, TC_FACE_ID_LEN) != 0) {
            records[kept++] = records[i];
        }
    }
    if (kept >= TC_MAX_FACES) {
        return kept;
    }
    tc_calib_record_t r = {.gravity = gravity};
    strncpy(r.id, id, TC_FACE_ID_LEN - 1);
    records[kept] = r;
    return kept + 1;
}
