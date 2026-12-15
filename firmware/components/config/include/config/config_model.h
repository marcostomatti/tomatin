#pragma once
/* The device config: one JSON document, validated in full, copied into one
 * immutable allocation. See the Config section of the design doc. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "core/face_detector.h" /* TC_MAX_FACES */

#define TC_CONFIG_MAX_BYTES 65536
#define TC_MAX_WIDGETS 24
#define TC_MAX_ASSETS 16
#define TC_ID_LEN 16
#define TC_WIDGET_TEXT_LEN 96
#define TC_SHA256_HEX_LEN 64
#define TC_ASSET_MAX_BYTES 131072
#define TC_CONFIG_SCHEMA_VERSION 1

typedef enum { TC_MODE_STANDALONE, TC_MODE_TETHERED } tc_mode_t;
typedef enum { TC_ACTION_NONE, TC_ACTION_TIMER } tc_action_type_t;

typedef struct {
    tc_action_type_t type;
    uint32_t duration_s;
} tc_action_t;

typedef struct {
    char id[TC_ID_LEN];
    char label[TC_ID_LEN];
    tc_action_t action;
} tc_face_cfg_t;

typedef enum {
    TC_SCREEN_IDLE,
    TC_SCREEN_PRESET,
    TC_SCREEN_RUNNING,
    TC_SCREEN_RINGING,
    TC_SCREEN_CHALLENGE,
    TC_SCREEN_COUNT
} tc_screen_id_t;

typedef enum { TC_W_LABEL, TC_W_CLOCK, TC_W_IMAGE, TC_W_ARC, TC_W_SECTOR_RING, TC_W_CHALLENGE } tc_widget_type_t;
typedef enum { TC_FONT_SMALL, TC_FONT_MEDIUM, TC_FONT_LARGE } tc_font_t; /* Montserrat 14 / 20 / 40 */

typedef struct {
    tc_widget_type_t type;
    int16_t x, y; /* centre */
    int16_t w, h;
    tc_font_t font;
    uint32_t color; /* 0xRRGGBB */
    char text[TC_WIDGET_TEXT_LEN];
    char asset[TC_ID_LEN];
} tc_widget_cfg_t;

typedef struct {
    tc_widget_cfg_t widgets[TC_MAX_WIDGETS];
    uint8_t count;
} tc_screen_cfg_t;

typedef struct {
    char id[TC_ID_LEN];
    char sha256[TC_SHA256_HEX_LEN + 1];
    uint32_t size;
} tc_asset_ref_t;

typedef struct {
    float tilt_threshold_deg;
    uint32_t tilt_dwell_ms;
    float sector_offset_deg;
    bool sector_mirror;
    uint32_t arming_ms;
    uint32_t long_press_ms;
    float face_window_deg;
    uint32_t face_settle_ms;
} tc_input_cfg_t;

typedef struct {
    uint32_t idle_timeout_s;
    char challenge[TC_ID_LEN];
    uint8_t rounds;
} tc_alarm_cfg_t;

typedef struct {
    uint16_t schema_version;
    tc_mode_t mode;
    tc_face_cfg_t faces[TC_MAX_FACES];
    uint8_t face_count;
    uint8_t home_face;
    tc_input_cfg_t input;
    tc_alarm_cfg_t alarm;
    tc_screen_cfg_t screens[TC_SCREEN_COUNT];
    tc_asset_ref_t assets[TC_MAX_ASSETS];
    uint8_t asset_count;
} tc_config_t;

typedef struct {
    char path[64];    /* e.g. "faces[1].action.duration_s"; "$" for the whole document */
    char message[96];
} tc_config_error_t;

/* Parses and validates json (len bytes). Returns one allocation to release
 * with tc_config_free, or NULL with *err describing the first error. */
tc_config_t *tc_config_parse(const char *json, size_t len, tc_config_error_t *err);
void tc_config_free(tc_config_t *cfg);

/* The declared asset with this id, or NULL. */
const tc_asset_ref_t *tc_config_find_asset(const tc_config_t *cfg, const char *id);
