#pragma once
/* Calibration belongs to the device and is keyed by face id; the config lists
 * faces by id. This maps one onto the other. */
#include <stdbool.h>
#include <stddef.h>
#include "core/face_detector.h"
#include "core/vec3.h"

#define TC_FACE_ID_LEN 16

typedef struct {
    char id[TC_FACE_ID_LEN];
    tc_vec3_t gravity;
} tc_calib_record_t;

/* Fills out->gravity in config face order, normalised. Returns false, with
 * *missing_index set, when a config face has no record (or TC_MAX_FACES when
 * there are too many faces). Records for faces not in the config are ignored. */
/* Keeps only records whose id is in face_ids, then adds or replaces the record
 * for id. Returns the new count (at most TC_MAX_FACES). */
size_t tc_calib_merge(tc_calib_record_t *records, size_t count, const char (*face_ids)[TC_FACE_ID_LEN],
                      size_t face_count, const char *id, tc_vec3_t gravity);
bool tc_calib_map(const char (*face_ids)[TC_FACE_ID_LEN], size_t face_count,
                  const tc_calib_record_t *records, size_t record_count,
                  tc_face_calib_t *out, size_t *missing_index);
