# Bring-up and Engine Core Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Build steps 1 and 2 of the design: the board's display, touch and IMU working, and a config-driven engine that builds screens from a JSON file, detects faces and tilt sectors, stores assets, and frees every byte of RAM and storage it stops using.

**Architecture:** An ESP-IDF v6.1.1 project in `firmware/`. Pure-C logic (geometry, face and tilt detection, templates, config parsing, asset and config stores) lives in components with no ESP-IDF or LVGL calls and is unit-tested on the Mac with Unity. Hardware and LVGL code sits in `board` and `ui` components and is checked on the device, including an on-device self-test for leaks.

**Tech Stack:** C11, ESP-IDF v6.1.1, LVGL 9.6.0, esp_lvgl_port 2.9.3, esp_lcd_gc9a01 2.0.4, esp_lcd_touch_cst816s 1.1.2, joltwallet/littlefs 1.23.4, yyjson 0.13.0 (vendored), Unity (from ESP-IDF).

**Spec:** `docs/superpowers/specs/2026-12-15-task-companion-design.md` (hardware facts: `docs/hardware.md`). Build steps 3–6 get their own plans.

## Global Constraints

- ESP-IDF v6.1.1, target `esp32s3`, 16 MB flash, 2 MB quad PSRAM.
- The user runs every install, clone, download and first dependency fetch. Agents never run them; they hand the lines.
- Pins: LCD SPI CLK 10, MOSI 11, MISO 12, CS 9, DC 8, RST 14, backlight 2 (PWM). I2C SDA 6, SCL 7 (touch + IMU). Touch INT 5, RST 13. IMU INT1 4, INT2 3. Battery ADC 1.
- Pure components (`core`, `config`, `assets`) include no ESP-IDF or LVGL headers.
- Spec defaults: tilt threshold 15°, tilt dwell 500 ms, sector offset 0°, arming 2000 ms, long press 1000 ms, face window 25°, idle timeout 20 s, challenge `simon` with 3 rounds, up to 5 sectors.
- Limits: config ≤ 65536 bytes, ≤ 20 faces, ≤ 24 widgets per screen, ≤ 16 assets, asset ≤ 131072 bytes, asset quota 2 MiB.
- Invalid config is rejected whole; the last good config stays active.
- Calibration lives in NVS, keyed by face id; the config never carries gravity vectors.
- State-update functions take state by value and return the new state.
- Coverage of the pure components ≥ 80% lines.
- Commit messages: `<type>: <description>`, ending with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. **A pushed config with an unclosed or unknown binding (`"{alarm.since"`, `"{nope}"`)**: validation rejects it, and rendering never reads past a buffer. Tests in Task 6 and Task 7.
2. **The device held between two faces, or in free fall**: the detector reports no face and does not flicker between two. Tests in Task 2.
3. **A write fails halfway while applying a config (storage full, power cut)**: the previous config is still the active one on the next load. Test in Task 9.
4. **An asset used only by the last good config**: garbage collection keeps it, so a rollback still has its image. Test in Task 8.
5. **A config at or just over a limit (25 widgets, 65537 bytes, 21 faces)**: rejected with an error that names the field, never truncated silently. Tests in Task 7.

---

## File structure

```
firmware/
  CMakeLists.txt                 project file
  sdkconfig.defaults             target, flash, PSRAM, LVGL options
  partitions.csv                 nvs, phy_init, factory app, storage (littlefs)
  data/config/active.json        initial config, flashed into the storage image
  main/
    CMakeLists.txt, idf_component.yml
    main.c                       boot sequence and engine loop
    default_config.json          built-in fallback config (embedded)
    selftest.c / selftest.h      on-device leak and quota tests (Kconfig)
    Kconfig.projbuild            TC_BRINGUP, TC_SELFTEST options
  components/
    core/        vec3, face_detector, tilt, face_view, still, calib_map, binding  (pure)
    config/      config_model.h, config_parse.c, config_store.c                (pure)
    assets/      asset_store.c                                                   (pure)
    yyjson/      yyjson.c, yyjson.h (vendored 0.13.0), CMakeLists.txt
    board/       display.c, touch.c, imu_qmi8658.c, calib_nvs.c, sha256.c       (device)
    ui/          screen.c, widgets.c, screen_manager.c, calib_screen.c, bringup.c (device)
  test_host/
    CMakeLists.txt               builds pure components + Unity for the Mac
    test_*.c                     one file per pure module
```

---

### Task 0: Toolchain and dependencies (the user runs these)

No code. The agent hands these lines and waits until the user confirms each worked.

- [ ] **Step 1: User installs ESP-IDF v6.1.1**

```bash
mkdir -p ~/esp && git clone -b v6.1.1 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
```

```bash
~/esp/esp-idf/install.sh esp32s3
```

```bash
. ~/esp/esp-idf/export.sh && idf.py --version
```

Expected: `ESP-IDF v6.1.1`.

- [ ] **Step 2: User vendors yyjson 0.13.0**

```bash
mkdir -p firmware/components/yyjson && curl -fL -o firmware/components/yyjson/yyjson.c https://raw.githubusercontent.com/ibireme/yyjson/0.13.0/src/yyjson.c && curl -fL -o firmware/components/yyjson/yyjson.h https://raw.githubusercontent.com/ibireme/yyjson/0.13.0/src/yyjson.h
```

The agent then reads both files in full before committing them, and records the source and version in `firmware/components/yyjson/README.md`.

Registry components (LVGL, esp_lvgl_port, GC9A01, CST816S, LittleFS) are fetched in Task 1, Step 4, also by the user.

---

### Task 1: Project skeleton and display bring-up

**Files:**
- Create: `firmware/CMakeLists.txt`, `firmware/sdkconfig.defaults`, `firmware/partitions.csv`, `firmware/main/CMakeLists.txt`, `firmware/main/idf_component.yml`, `firmware/main/main.c`
- Create: `firmware/components/board/CMakeLists.txt`, `firmware/components/board/include/board/display.h`, `firmware/components/board/display.c`
- Create: `firmware/components/yyjson/CMakeLists.txt`, `firmware/components/yyjson/README.md`
- Modify: `.gitignore` (add `firmware/build/`, `firmware/managed_components/`, `firmware/sdkconfig`, `build/`)

**Interfaces:**
- Produces: `esp_err_t board_display_init(lv_display_t **out_disp);` (initialises SPI, GC9A01 panel, LVGL port, backlight PWM). `void board_backlight_set(uint8_t percent);` (0–100, LEDC PWM on GPIO2).

- [ ] **Step 1: Write `idf_component.yml`**

```yaml
dependencies:
  idf: ">=6.1"
  lvgl/lvgl: "~9.6.0"
  espressif/esp_lvgl_port: "~2.9.3"
  espressif/esp_lcd_gc9a01: "~2.0.4"
  espressif/esp_lcd_touch_cst816s: "~1.1.2"
  joltwallet/littlefs: "~1.23.4"
```

- [ ] **Step 2: Write `partitions.csv`**

```
# Name,     Type, SubType, Offset,  Size
nvs,        data, nvs,     0x9000,  0x6000
phy_init,   data, phy,     0xf000,  0x1000
factory,    app,  factory, 0x10000, 0x400000
storage,    data, littlefs,,        0x800000
```

- [ ] **Step 3: Write `sdkconfig.defaults`** with these values

```
CONFIG_IDF_TARGET="esp32s3"
CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y
CONFIG_PARTITION_TABLE_CUSTOM=y
CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions.csv"
CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_240=y
CONFIG_SPIRAM=y
CONFIG_SPIRAM_MODE_QUAD=y
CONFIG_SPIRAM_USE_MALLOC=y
CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=16384
CONFIG_LV_COLOR_DEPTH_16=y
CONFIG_LV_USE_CLIB_MALLOC=y
CONFIG_LV_USE_CLIB_STRING=y
CONFIG_LV_USE_CLIB_SPRINTF=y
CONFIG_LV_CACHE_DEF_SIZE=262144
CONFIG_LV_USE_FS_POSIX=y
CONFIG_LV_FS_POSIX_LETTER=83
CONFIG_LV_FS_POSIX_PATH="/storage"
CONFIG_LV_FONT_MONTSERRAT_14=y
CONFIG_LV_FONT_MONTSERRAT_20=y
CONFIG_LV_FONT_MONTSERRAT_40=y
```

LVGL allocates through `malloc`, so allocations above 16 KB land in PSRAM and every LVGL byte shows up in `heap_caps` figures (spec, Resource lifecycle). Letter 83 is `S`, mapped to `/storage`.

- [ ] **Step 4: User fetches the registry components**

```bash
cd firmware && idf.py set-target esp32s3 && idf.py reconfigure
```

Expected: `managed_components/` holds lvgl, esp_lvgl_port, esp_lcd_gc9a01, esp_lcd_touch_cst816s, esp_lcd_touch, littlefs. The agent records the resolved versions from `firmware/dependencies.lock` in the commit message.

- [ ] **Step 5: Implement `board_display_init` and `board_backlight_set` in `display.c`**

SPI2 host at 40 MHz with the pins from Global Constraints; `esp_lcd_new_panel_gc9a01`; `lvgl_port_init` then `lvgl_port_add_disp` with a 240×40 double buffer in internal DMA RAM; LEDC timer at 5 kHz, 10-bit, on GPIO2. `main.c` calls it, sets backlight 80%, and shows a centred label "tomatin" under `lvgl_port_lock`.

- [ ] **Step 6: Build**

Run: `cd firmware && idf.py build`
Expected: `Project build complete`.

- [ ] **Step 7: User flashes and looks at the screen**

```bash
ls /dev/cu.*
```

```bash
cd firmware && idf.py -p /dev/cu.wchusbserial<ID> flash monitor
```

Expected: "tomatin" centred and readable on the round screen; the monitor shows no `E (` lines.

- [ ] **Step 8: Commit**

```bash
git add .gitignore firmware/
git commit -m "feat: add ESP-IDF project and GC9A01 display bring-up"
```

---

### Task 2: Host test harness, vectors and face detector

**Files:**
- Create: `firmware/test_host/CMakeLists.txt`
- Create: `firmware/components/core/CMakeLists.txt`, `include/core/vec3.h`, `vec3.c`, `include/core/face_detector.h`, `face_detector.c`
- Test: `firmware/test_host/test_vec3.c`, `firmware/test_host/test_face_detector.c`

**Interfaces:**
- Produces:
  - `typedef struct { float x, y, z; } tc_vec3_t;`
  - `float tc_vec3_dot(tc_vec3_t a, tc_vec3_t b);` `float tc_vec3_norm(tc_vec3_t v);` `tc_vec3_t tc_vec3_normalize(tc_vec3_t v);` (zero in → zero out) `tc_vec3_t tc_vec3_sub(tc_vec3_t a, tc_vec3_t b);` `tc_vec3_t tc_vec3_scale(tc_vec3_t v, float k);` `tc_vec3_t tc_vec3_cross(tc_vec3_t a, tc_vec3_t b);` `float tc_vec3_angle_deg(tc_vec3_t a, tc_vec3_t b);` (0–180; 180 when either is zero)
  - `#define TC_FACE_NONE (-1)`, `#define TC_MAX_FACES 20`
  - `typedef struct { tc_vec3_t gravity[TC_MAX_FACES]; int count; } tc_face_calib_t;` (normalised vectors, index = config face index)
  - `int tc_face_nearest(const tc_face_calib_t *c, tc_vec3_t accel, float window_deg);`
  - `typedef struct { int stable; int candidate; uint32_t candidate_since_ms; } tc_face_state_t;`
  - `tc_face_state_t tc_face_state_initial(void);` (stable and candidate `TC_FACE_NONE`)
  - `tc_face_state_t tc_face_step(tc_face_state_t s, const tc_face_calib_t *c, tc_vec3_t accel, uint32_t now_ms, float window_deg, uint32_t settle_ms);`
  - Free-fall rule: `|accel| < 0.3 g` counts as `TC_FACE_NONE`.

- [ ] **Step 1: Write `test_host/CMakeLists.txt`**

Builds Unity from `$ENV{IDF_PATH}/components/unity/unity/src/unity.c`, a static library per pure component (`core`, later `config`, `assets`, `yyjson`), one executable per `test_*.c` registered with `add_test`. Option `TC_COVERAGE` adds `-fprofile-instr-generate -fcoverage-mapping`. C11, `-Wall -Wextra -Werror`.

- [ ] **Step 2: Write the failing tests**

```c
// test_vec3.c
void test_angle_between_axes_is_90(void) {
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 90.0f, tc_vec3_angle_deg((tc_vec3_t){1,0,0}, (tc_vec3_t){0,1,0}));
}
void test_angle_with_zero_vector_is_180(void) {
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 180.0f, tc_vec3_angle_deg((tc_vec3_t){0,0,0}, (tc_vec3_t){0,0,1}));
}
void test_normalize_zero_stays_zero(void) {
    tc_vec3_t v = tc_vec3_normalize((tc_vec3_t){0,0,0});
    TEST_ASSERT_EQUAL_FLOAT(0.0f, tc_vec3_norm(v));
}

// test_face_detector.c — calib: face 0 = (0,0,1), face 1 = (0.894,0,0.447) (63.4° apart), face 2 = (0,0,-1)
void test_nearest_picks_closest_within_window(void);      // accel (0.05,0,0.98) → 0
void test_nearest_none_beyond_window(void);               // accel (0.5,0,0.866): 30° from face 0, 33.4° from face 1 → NONE with window 25
void test_free_fall_is_none(void);                        // accel (0.1,0,0.1) → NONE
void test_new_face_needs_settle_time(void);               // stable 0; face 1 seen at t=1000; step t=1200 → stable 0; t=1300 → stable 1 (settle 300)
void test_brief_pass_does_not_change_stable(void);        // stable 0; face 1 for 100 ms then back to 0 → stable stays 0 throughout
void test_between_faces_settles_to_none_without_flicker(void); // alternating samples 30° / 33° between faces 0 and 1 for 1 s → stable NONE after 300 ms, never 1
```

Each test body asserts the exact index named in its comment.

- [ ] **Step 3: Run to see them fail**

Run: `cmake -S firmware/test_host -B build/host && cmake --build build/host && ctest --test-dir build/host --output-on-failure`
Expected: build fails, `tc_vec3_angle_deg` undeclared.

- [ ] **Step 4: Implement `vec3.c` and `face_detector.c`**

`tc_face_step`: compute the nearest face (or NONE); if it differs from `s.candidate`, the candidate becomes it with `candidate_since_ms = now_ms`; when `now_ms - candidate_since_ms >= settle_ms`, `stable = candidate`.

- [ ] **Step 5: Run the tests**

Run: `cmake --build build/host && ctest --test-dir build/host --output-on-failure`
Expected: all pass.

- [ ] **Step 6: Commit**

```bash
git add firmware/test_host firmware/components/core
git commit -m "feat: add host test harness and face detector"
```

---

### Task 3: Tilt sectors

**Files:**
- Create: `firmware/components/core/include/core/tilt.h`, `tilt.c`
- Test: `firmware/test_host/test_tilt.c`

**Interfaces:**
- Consumes: `tc_vec3_t` and helpers (Task 2).
- Produces:
  - `typedef struct { int sectors; float threshold_deg; uint32_t dwell_ms; float offset_deg; bool mirror; float max_tilt_deg; } tc_tilt_params_t;` (`max_tilt_deg` 40: beyond it the device is changing face, not tilting)
  - `float tc_tilt_screen_angle_deg(tc_vec3_t home_gravity, tc_vec3_t accel, const tc_tilt_params_t *p);` (0–360, 0 = screen top, clockwise)
  - `int tc_tilt_sector_of(const tc_tilt_params_t *p, float screen_angle_deg);` (sector 0 centred on 0°)
  - `typedef enum { TC_TILT_LEVEL, TC_TILT_HOLDING, TC_TILT_LATCHED } tc_tilt_phase_t;`
  - `typedef struct { tc_tilt_phase_t phase; int sector; uint32_t since_ms; } tc_tilt_state_t;`
  - `typedef struct { tc_tilt_state_t state; int chosen; } tc_tilt_result_t;` (`chosen` −1 when nothing chosen this step)
  - `tc_tilt_state_t tc_tilt_state_initial(void);`
  - `tc_tilt_result_t tc_tilt_step(tc_tilt_state_t s, const tc_tilt_params_t *p, tc_vec3_t home_gravity, tc_vec3_t accel, uint32_t now_ms);`
  - Re-level rule: from LATCHED, the tilt must drop below `threshold_deg - 5` to return to LEVEL.

- [ ] **Step 1: Write the failing tests** (params: 5 sectors, threshold 15, dwell 500, offset 0, mirror false, max 40; home gravity (0,0,1))

```c
void test_sector_boundaries(void);            // 0→0, 35.9→0, 36.1→1, 324.1→0, 323.9→4, 359→0
void test_mirror_flips_direction(void);       // mirror true: angle 72 → sector 4
void test_level_emits_nothing(void);          // 2 s of (0,0,1) → chosen always -1
void test_hold_past_dwell_chooses_once(void); // 20° tilt toward angle 144 (sector 2): t=0..499 → -1; t=500 → 2; t=500..2000 → -1
void test_short_hold_chooses_nothing(void);   // 20° tilt for 300 ms then level → never chosen
void test_relevel_allows_next_choice(void);   // choose 2, go to 8° (below 10), tilt again 600 ms → chosen 2 again
void test_moving_to_other_sector_restarts_dwell(void); // 300 ms in sector 1, then 300 ms in sector 2 → nothing; at 500 ms in sector 2 → 2
void test_face_change_tilt_is_ignored(void);  // 60° tilt held 1 s → never chosen
```

- [ ] **Step 2: Run to see them fail**

Run: `cmake --build build/host && ctest --test-dir build/host -R tilt --output-on-failure`
Expected: FAIL, `tc_tilt_step` undeclared.

- [ ] **Step 3: Implement `tilt.c`**

Screen angle: build a basis in the plane perpendicular to `home_gravity` (u = normalise(x̂ − (x̂·h)h), v = h × u), project the accel's horizontal part on u and v, angle = atan2(v, u) in degrees, apply mirror (negate) and `offset_deg`, wrap to 0–360. Tilt magnitude = angle between `accel` and `home_gravity`.

- [ ] **Step 4: Run the tests**

Run: `ctest --test-dir build/host -R tilt --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add firmware/components/core firmware/test_host
git commit -m "feat: add tilt-to-sector selection"
```

---

### Task 4: Face view (screen visibility and rotation)

**Files:**
- Create: `firmware/components/core/include/core/face_view.h`, `face_view.c`
- Test: `firmware/test_host/test_face_view.c`

**Interfaces:**
- Consumes: `tc_vec3_t`, `tc_tilt_params_t`, `tc_tilt_screen_angle_deg` (Tasks 2–3).
- Produces:
  - `typedef struct { bool screen_visible; float rotation_deg; } tc_face_view_t;`
  - `tc_face_view_t tc_face_view(tc_vec3_t home_gravity, tc_vec3_t face_gravity, const tc_tilt_params_t *p, float visible_max_deg);` (`visible_max_deg` 75 per spec)

- [ ] **Step 1: Write the failing tests** (home (0,0,1))

```c
void test_home_face_visible_no_rotation(void);    // face (0,0,1) → visible, rotation 0 ±0.5
void test_neighbour_face_visible(void);           // face at 63.4° → visible
void test_far_face_not_visible(void);             // face at 116.6° → not visible
void test_opposite_face_not_visible(void);        // (0,0,-1) → not visible
void test_rotation_points_content_uphill(void);   // face (0.894,0,0.447): rotation equals tc_tilt_screen_angle_deg(home, face) ±0.5
```

- [ ] **Step 2: Run to see them fail**

Run: `cmake --build build/host && ctest --test-dir build/host -R face_view --output-on-failure`
Expected: FAIL, undeclared.

- [ ] **Step 3: Implement `tc_face_view`** (visible when `tc_vec3_angle_deg(home, face) <= visible_max_deg`; rotation 0 for the home face, else the screen angle of the face's gravity).

- [ ] **Step 4: Run the tests**

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add firmware/components/core firmware/test_host
git commit -m "feat: derive screen visibility and rotation per face"
```

---

### Task 5: Stillness and calibration mapping

**Files:**
- Create: `firmware/components/core/include/core/still.h`, `still.c`, `include/core/calib_map.h`, `calib_map.c`
- Test: `firmware/test_host/test_still.c`, `firmware/test_host/test_calib_map.c`

**Interfaces:**
- Consumes: `tc_vec3_t`, `tc_face_calib_t`.
- Produces:
  - `bool tc_still_mean(const tc_vec3_t *samples, size_t n, float max_dev_g, tc_vec3_t *mean_out);` (true when every sample is within `max_dev_g` of the mean; calibration uses 50 samples at 50 Hz, `max_dev_g` 0.03)
  - `typedef struct { char id[16]; tc_vec3_t gravity; } tc_calib_record_t;`
  - `bool tc_calib_map(const char (*face_ids)[16], size_t face_count, const tc_calib_record_t *records, size_t record_count, tc_face_calib_t *out, size_t *missing_index);` (false and the first missing face's index when a config face has no record)

- [ ] **Step 1: Write the failing tests**

```c
void test_still_samples_give_mean(void);          // 50 samples (0,0,1)±0.01 → true, mean (0,0,1)±0.01
void test_moving_samples_not_still(void);         // one sample (0.2,0,1) → false
void test_map_orders_by_config_faces(void);       // ids [b,a], records [a,b] → out.gravity[0] = b's vector
void test_map_reports_first_missing(void);        // ids [a,c], records [a] → false, missing_index 1
void test_map_ignores_extra_records(void);        // records for faces not in config → ignored, true
```

- [ ] **Step 2: Run to see them fail**

Run: `cmake --build build/host && ctest --test-dir build/host -R "still|calib" --output-on-failure`
Expected: FAIL.

- [ ] **Step 3: Implement both modules** (`tc_calib_map` normalises each vector it copies).

- [ ] **Step 4: Run the tests**

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add firmware/components/core firmware/test_host
git commit -m "feat: add stillness check and calibration-to-config mapping"
```

---

### Task 6: Binding templates

**Files:**
- Create: `firmware/components/core/include/core/binding.h`, `binding.c`
- Test: `firmware/test_host/test_binding.c`

**Interfaces:**
- Produces:
  - `#define TC_TPL_MAX_SEGMENTS 8`, `#define TC_TPL_SEG_LEN 48`
  - `typedef enum { TC_SEG_TEXT, TC_SEG_KEY } tc_seg_kind_t;`
  - `typedef struct { tc_seg_kind_t kind; char text[TC_TPL_SEG_LEN]; } tc_seg_t;`
  - `typedef struct { tc_seg_t seg[TC_TPL_MAX_SEGMENTS]; int count; } tc_template_t;`
  - `typedef enum { TC_TPL_OK, TC_TPL_UNCLOSED, TC_TPL_UNKNOWN_KEY, TC_TPL_TOO_LONG } tc_tpl_err_t;`
  - `tc_tpl_err_t tc_template_parse(const char *src, tc_template_t *out);`
  - `bool tc_binding_key_known(const char *key);` Known keys: `time.hm`, `face.label`, `preset.label`, `preset.duration`, `timer.remaining`, `timer.count`, `alarm.since`, `alarm.count`.
  - `typedef bool (*tc_value_fn)(const char *key, char *buf, size_t len, void *ctx);`
  - `size_t tc_template_render(const tc_template_t *t, tc_value_fn fn, void *ctx, char *out, size_t out_len);` (always NUL-terminates; a key whose `fn` returns false renders `--`)

- [ ] **Step 1: Write the failing tests**

```c
void test_plain_text_is_one_segment(void);        // "Ready" → OK, 1 TEXT
void test_key_then_text(void);                    // "{alarm.since} ago" → OK, KEY "alarm.since", TEXT " ago"
void test_unclosed_brace_rejected(void);          // "{alarm.since" → TC_TPL_UNCLOSED
void test_unknown_key_rejected(void);             // "{nope}" → TC_TPL_UNKNOWN_KEY
void test_too_many_segments_rejected(void);       // "{time.hm}a{time.hm}b{time.hm}c{time.hm}d{time.hm}" (9 segs) → TC_TPL_TOO_LONG
void test_render_substitutes_values(void);        // fn gives "05:00" → "05:00 ago"
void test_render_missing_value_shows_dashes(void);// fn returns false → "-- ago"
void test_render_truncates_safely(void);          // out_len 4 → "05:" and NUL, returns 3
```

- [ ] **Step 2: Run to see them fail**

Run: `cmake --build build/host && ctest --test-dir build/host -R binding --output-on-failure`
Expected: FAIL.

- [ ] **Step 3: Implement `binding.c`**

- [ ] **Step 4: Run the tests**

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add firmware/components/core firmware/test_host
git commit -m "feat: add text binding templates"
```

---

### Task 7: Config model, parsing and validation

**Files:**
- Create: `firmware/components/config/CMakeLists.txt`, `include/config/config_model.h`, `config_parse.c`
- Create: `firmware/test_host/fixtures/minimal.json`, `firmware/test_host/fixtures/full.json`
- Test: `firmware/test_host/test_config_parse.c`
- Modify: `firmware/test_host/CMakeLists.txt` (add `config` and `yyjson` libraries)

**Interfaces:**
- Consumes: `tc_template_parse`, `tc_binding_key_known` (Task 6), yyjson.
- Produces (in `config_model.h`):
  - Limits: `TC_CONFIG_MAX_BYTES 65536`, `TC_MAX_FACES 20` (shared with core), `TC_MAX_WIDGETS 24`, `TC_MAX_ASSETS 16`.
  - `typedef enum { TC_MODE_STANDALONE, TC_MODE_TETHERED } tc_mode_t;`
  - `typedef enum { TC_ACTION_NONE, TC_ACTION_TIMER } tc_action_type_t;`
  - `typedef struct { tc_action_type_t type; uint32_t duration_s; } tc_action_t;`
  - `typedef struct { char id[16]; char label[16]; tc_action_t action; } tc_face_cfg_t;`
  - `typedef enum { TC_SCREEN_IDLE, TC_SCREEN_PRESET, TC_SCREEN_RUNNING, TC_SCREEN_RINGING, TC_SCREEN_CHALLENGE, TC_SCREEN_COUNT } tc_screen_id_t;`
  - `typedef enum { TC_W_LABEL, TC_W_CLOCK, TC_W_IMAGE, TC_W_ARC, TC_W_SECTOR_RING, TC_W_CHALLENGE } tc_widget_type_t;`
  - `typedef enum { TC_FONT_SMALL, TC_FONT_MEDIUM, TC_FONT_LARGE } tc_font_t;` (Montserrat 14 / 20 / 40)
  - `typedef struct { tc_widget_type_t type; int16_t x, y, w, h; tc_font_t font; uint32_t color; char text[96]; char asset[16]; } tc_widget_cfg_t;` (`x`,`y` = centre)
  - `typedef struct { tc_widget_cfg_t widgets[TC_MAX_WIDGETS]; uint8_t count; } tc_screen_cfg_t;`
  - `typedef struct { char id[16]; char sha256[65]; uint32_t size; } tc_asset_ref_t;`
  - `typedef struct { float tilt_threshold_deg; uint32_t tilt_dwell_ms; float sector_offset_deg; bool sector_mirror; uint32_t arming_ms; uint32_t long_press_ms; float face_window_deg; uint32_t face_settle_ms; } tc_input_cfg_t;`
  - `typedef struct { uint32_t idle_timeout_s; char challenge[16]; uint8_t rounds; } tc_alarm_cfg_t;`
  - `typedef struct { uint16_t schema_version; tc_mode_t mode; tc_face_cfg_t faces[TC_MAX_FACES]; uint8_t face_count; uint8_t home_face; tc_input_cfg_t input; tc_alarm_cfg_t alarm; tc_screen_cfg_t screens[TC_SCREEN_COUNT]; tc_asset_ref_t assets[TC_MAX_ASSETS]; uint8_t asset_count; } tc_config_t;`
  - `typedef struct { char path[64]; char message[96]; } tc_config_error_t;`
  - `tc_config_t *tc_config_parse(const char *json, size_t len, tc_config_error_t *err);` (one allocation; NULL and `err` filled on any error)
  - `void tc_config_free(tc_config_t *cfg);`
  - `const tc_asset_ref_t *tc_config_find_asset(const tc_config_t *cfg, const char *id);`

Validation rules (each produces an error whose `path` names the field, e.g. `faces[1].action.duration_s`):

| Field | Rule | Default when absent |
|---|---|---|
| input length | ≤ 65536 bytes | — |
| `schema_version` | must be 1 | required |
| `mode` | `standalone` or `tethered` | `standalone` |
| `faces` | 1–20 entries, unique `id` (1–15 chars), `label` ≤ 15 chars | required |
| `faces[].action.type` | `timer` | no action |
| `faces[].action.duration_s` | 1–86400 | required with `timer` |
| `home_face` | an existing face id | required |
| `input.tilt_threshold_deg` | 5–45 | 15 |
| `input.tilt_dwell_ms` | 100–5000 | 500 |
| `input.sector_offset_deg` | 0–359 | 0 |
| `input.sector_mirror` | bool | false |
| `input.arming_ms` | 500–10000 | 2000 |
| `input.long_press_ms` | 300–5000 | 1000 |
| `input.face_window_deg` | 10–30 | 25 |
| `input.face_settle_ms` | 100–2000 | 300 |
| `alarm.idle_timeout_s` | 5–600 | 20 |
| `alarm.challenge.type` | `safe`, `simon`, `choice` | `simon` |
| `alarm.challenge.rounds` | 1–10 | 3 |
| `screens` keys | `idle`, `preset`, `running`, `ringing`, `challenge` | missing screen = empty |
| `screens.*` | ≤ 24 widgets | — |
| widget `widget` | `label`, `clock`, `image`, `arc`, `sector_ring`, `challenge` | required |
| widget `x`, `y` | 0–240 | 120 |
| widget `w`, `h` | 0–240 | 0 |
| widget `font` | `small`, `medium`, `large` | `medium` |
| widget `color` | `#RRGGBB` | `#FFFFFF` |
| widget `text` | ≤ 95 chars, parses with `tc_template_parse` | `""` |
| widget `asset` | required for `image`; must name a declared asset | — |
| `assets` | ≤ 16, unique `id`, `sha256` 64 lowercase hex, `size` 1–131072 | none |

- [ ] **Step 1: Write the fixtures**

`minimal.json`: schema 1, faces `home` and `f1` (timer 1500 s), `home_face` `home`, no other keys. `full.json`: the spec's config sketch plus one `image` widget on `idle` referencing asset `bg1`.

- [ ] **Step 2: Write the failing tests**

```c
void test_minimal_config_gets_defaults(void);   // tilt 15, dwell 500, arming 2000, long press 1000, window 25, settle 300, idle 20, "simon", rounds 3, mode standalone
void test_full_config_parses(void);             // 2 faces, ringing has 2 widgets, image widget asset "bg1"
void test_rejection_table(void);                // each row: mutate minimal.json → NULL and err.path equals expected
```

Rows for `test_rejection_table`, each a JSON string and its expected `path`:

| Mutation | Expected `err.path` |
|---|---|
| `schema_version: 2` | `schema_version` |
| duplicate face id `f1` | `faces[2].id` |
| `home_face: "x"` | `home_face` |
| action type `alarm` | `faces[1].action.type` |
| `duration_s: 0` | `faces[1].action.duration_s` |
| screen key `menu` | `screens.menu` |
| widget `button` | `screens.idle[0].widget` |
| text `"{nope}"` | `screens.idle[0].text` |
| text `"{alarm.since"` | `screens.idle[0].text` |
| image with undeclared asset `zz` | `screens.idle[0].asset` |
| 25 widgets on `idle` | `screens.idle` |
| 21 faces | `faces` |
| 65537-byte input (padded with spaces) | `$` |
| `"{"` (malformed JSON) | `$` |

- [ ] **Step 3: Run to see them fail**

Run: `cmake -S firmware/test_host -B build/host && cmake --build build/host && ctest --test-dir build/host -R config_parse --output-on-failure`
Expected: FAIL, `tc_config_parse` undeclared.

- [ ] **Step 4: Implement `config_parse.c`**

Read with `yyjson_read_opts` and the default allocator (never the pool allocator, which has an open advisory), copy into one `calloc`'d `tc_config_t`, free the yyjson document before returning. Stop at the first error.

- [ ] **Step 5: Run the tests**

Expected: PASS.

- [ ] **Step 6: Commit**

```bash
git add firmware/components/config firmware/test_host
git commit -m "feat: parse and validate the device config"
```

---

### Task 8: Asset store

**Files:**
- Create: `firmware/components/assets/CMakeLists.txt`, `include/assets/asset_store.h`, `asset_store.c`
- Test: `firmware/test_host/test_asset_store.c` (works in a fresh `mkdtemp` directory per test)

**Interfaces:**
- Consumes: `tc_config_t`, `tc_asset_ref_t` (Task 7).
- Produces:
  - `typedef bool (*tc_hash_fn)(const uint8_t *data, size_t len, char out_hex[65]);`
  - `typedef struct { char root[64]; uint32_t max_asset_bytes; uint32_t quota_bytes; tc_hash_fn hash; } tc_asset_store_t;` (device defaults 131072 and 2097152; root `/storage`)
  - `typedef enum { TC_ASSET_OK, TC_ASSET_HASH_MISMATCH, TC_ASSET_TOO_BIG, TC_ASSET_QUOTA, TC_ASSET_IO } tc_asset_err_t;`
  - `tc_asset_err_t tc_asset_put(const tc_asset_store_t *s, const char *sha256, const uint8_t *data, size_t len);` (writes `<root>/assets/<sha>.tmp`, then renames to `<sha>.bin`; putting an existing hash is OK and writes nothing)
  - `bool tc_asset_exists(const tc_asset_store_t *s, const char *sha256, uint32_t *size_out);`
  - `bool tc_asset_path(const tc_asset_store_t *s, const char *sha256, char *out, size_t out_len);`
  - `uint32_t tc_asset_used_bytes(const tc_asset_store_t *s);`
  - `int tc_asset_gc(const tc_asset_store_t *s, const tc_config_t *const *keep, size_t keep_count);` (deletes every `.bin` not referenced by a kept config and every `.tmp`; returns files deleted, −1 on I/O error)

- [ ] **Step 1: Write the failing tests** (the fake hash returns the hex of the data's first byte repeated to 64 chars)

```c
void test_put_then_exists_with_size(void);
void test_put_hash_mismatch_writes_nothing(void);    // used bytes unchanged
void test_put_too_big_rejected(void);                // 131073 bytes → TC_ASSET_TOO_BIG
void test_put_over_quota_writes_nothing(void);       // quota 1000, existing 800, put 300 → TC_ASSET_QUOTA, used 800
void test_gc_deletes_unreferenced(void);             // assets X, Y; keep config refs Y → X gone, returns 1
void test_gc_keeps_last_good_assets(void);           // active refs Y, last-good refs X → both kept
void test_gc_removes_tmp_leftovers(void);            // stray "<sha>.tmp" → deleted
void test_used_bytes_return_to_baseline_after_gc(void);
```

- [ ] **Step 2: Run to see them fail**

Run: `cmake --build build/host && ctest --test-dir build/host -R asset --output-on-failure`
Expected: FAIL.

- [ ] **Step 3: Implement `asset_store.c`** with POSIX calls only (`fopen`, `fwrite`, `fflush`, `fsync`, `rename`, `opendir`, `stat`, `unlink`); the same code runs on LittleFS through the ESP-IDF VFS.

- [ ] **Step 4: Run the tests**

Expected: PASS.

- [ ] **Step 5: Commit**

```bash
git add firmware/components/assets firmware/test_host
git commit -m "feat: add content-addressed asset store with quota and cleanup"
```

---

### Task 9: Config store (apply, load, rollback, cleanup)

**Files:**
- Create: `firmware/components/config/include/config/config_store.h`, `config_store.c`
- Test: `firmware/test_host/test_config_store.c`

**Interfaces:**
- Consumes: `tc_config_parse`, `tc_config_free` (Task 7); `tc_asset_store_t`, `tc_asset_exists`, `tc_asset_gc` (Task 8).
- Produces:
  - `typedef enum { TC_STORE_OK, TC_STORE_INVALID, TC_STORE_MISSING_ASSET, TC_STORE_IO } tc_store_err_t;`
  - `tc_store_err_t tc_config_store_apply(const char *root, const tc_asset_store_t *assets, const char *json, size_t len, tc_config_error_t *err);`
    Order: parse and validate → every referenced asset exists with the declared size → write `<root>/config/active.tmp` (flush + fsync) → rename `active.json` to `last_good.json` → rename `active.tmp` to `active.json` → GC assets keeping active and last good.
  - `tc_config_t *tc_config_store_load_active(const char *root, tc_config_error_t *err);` (falls back to `last_good.json` when `active.json` is missing or invalid; NULL when neither loads)
  - Test seam: `void tc_config_store_set_fail_after(int writes);` (host builds only, `#ifdef TC_HOST_TEST`: the Nth file write fails)

- [ ] **Step 1: Write the failing tests**

```c
void test_apply_then_load_round_trip(void);
void test_invalid_config_keeps_previous(void);        // apply A, apply broken → TC_STORE_INVALID, load gives A
void test_missing_asset_rejected(void);               // refs bg1 not in store → TC_STORE_MISSING_ASSET, nothing written
void test_failed_write_keeps_previous(void);          // apply A; fail_after(0); apply B → TC_STORE_IO; load gives A; no .tmp left after next GC
void test_corrupt_active_falls_back_to_last_good(void); // overwrite active.json with "{" → load gives last good
void test_apply_collects_unused_assets(void);         // A(X), B(none), C(none) → X gone
```

- [ ] **Step 2: Run to see them fail**

Run: `cmake --build build/host && ctest --test-dir build/host -R config_store --output-on-failure`
Expected: FAIL.

- [ ] **Step 3: Implement `config_store.c`**

- [ ] **Step 4: Run all host tests and coverage**

Run: `cmake -S firmware/test_host -B build/host-cov -DTC_COVERAGE=ON && cmake --build build/host-cov && LLVM_PROFILE_FILE=build/host-cov/%p.profraw ctest --test-dir build/host-cov && xcrun llvm-profdata merge -o build/host-cov/all.profdata build/host-cov/*.profraw && xcrun llvm-cov report $(ls build/host-cov/test_* | sed 's/^/-object=/' | tr '\n' ' ') -instr-profile=build/host-cov/all.profdata firmware/components/core firmware/components/config firmware/components/assets`
Expected: every test passes; TOTAL line coverage ≥ 80%.

- [ ] **Step 5: Commit**

```bash
git add firmware/components/config firmware/test_host
git commit -m "feat: apply configs atomically with rollback and asset cleanup"
```

---

### Task 10: IMU and touch drivers, bring-up screen

**Files:**
- Create: `firmware/components/board/include/board/imu.h`, `imu_qmi8658.c`, `include/board/touch.h`, `touch.c`
- Create: `firmware/components/ui/CMakeLists.txt`, `include/ui/bringup.h`, `bringup.c`
- Create: `firmware/main/Kconfig.projbuild` (`TC_BRINGUP` bool, default y; `TC_SELFTEST` bool, default n)
- Modify: `firmware/main/main.c`

**Interfaces:**
- Consumes: `board_display_init` (Task 1), `tc_tilt_*`, `tc_vec3_t` (Tasks 2–3).
- Produces:
  - `esp_err_t board_i2c_init(i2c_master_bus_handle_t *out);` (I2C0, SDA 6, SCL 7, 400 kHz, shared bus)
  - `esp_err_t board_imu_init(i2c_master_bus_handle_t bus);` (probes 0x6B then 0x6A; `WHO_AM_I` reg 0x00 must read 0x05; accel ±4 g)
  - `esp_err_t board_imu_read_accel(tc_vec3_t *out_g);` (in g)
  - `esp_err_t board_touch_init(i2c_master_bus_handle_t bus, lv_display_t *disp, lv_indev_t **out);` (CST816S at 0x15, INT 5, RST 13, registered with `lvgl_port_add_touch`)
  - `void ui_bringup_show(void);` `void ui_bringup_update(tc_vec3_t accel, float screen_angle_deg, int sector, int face);`

QMI8658 register use (check each against the datasheet while implementing): soft reset write 0xB0 to 0x60; CTRL1 0x02 bit 6 = address auto-increment; CTRL2 0x03 = accel range ±4 g and ODR 125 Hz; CTRL7 0x08 bit 0 = accel enable; accel data 0x35–0x3A little-endian int16; ±4 g scale 8192 LSB/g.

- [ ] **Step 1: Implement the drivers and the bring-up screen**

The bring-up screen shows accel x/y/z to two decimals, the screen angle, a 5-sector ring with the current sector filled, and the detected face index (from a temporary calibration with home = the first reading at boot). `main.c` runs a 50 Hz task reading the IMU and updating it under `lvgl_port_lock` when `CONFIG_TC_BRINGUP` is set.

- [ ] **Step 2: Build**

Run: `cd firmware && idf.py build`
Expected: `Project build complete`.

- [ ] **Step 3: User checks on the device**

```bash
cd firmware && idf.py -p /dev/cu.wchusbserial<ID> flash monitor
```

Expected, each checked by the user:
1. Flat on the table, screen up: accel ≈ (0, 0, ±1).
2. Tilting toward the screen's top edge fills the sector at the top. If it fills another, note the angle shown; the agent sets the default `sector_offset_deg` and `sector_mirror` from it in `default_config.json` (Task 13).
3. Touching the screen logs a press in the monitor.

- [ ] **Step 4: Commit**

```bash
git add firmware/
git commit -m "feat: add QMI8658 and CST816S drivers with a bring-up screen"
```

---

### Task 11: Calibration storage and calibration mode

**Files:**
- Create: `firmware/components/board/include/board/calib_nvs.h`, `calib_nvs.c`
- Create: `firmware/components/ui/include/ui/calib_screen.h`, `calib_screen.c`

**Interfaces:**
- Consumes: `tc_calib_record_t`, `tc_still_mean`, `tc_calib_map` (Task 5); `board_imu_read_accel` (Task 10); `tc_config_t` (Task 7).
- Produces:
  - `esp_err_t calib_nvs_load(tc_calib_record_t *out, size_t cap, size_t *count);` (namespace `tc_calib`, key `faces`, one blob)
  - `esp_err_t calib_nvs_save(const tc_calib_record_t *records, size_t count);`
  - `void ui_calib_run(const tc_config_t *cfg, size_t start_index);` (blocking flow: for each face from `start_index`, show "Next: face <label>", wait until the device has moved off the previous face and then been still for 1 s (50 samples, `max_dev_g` 0.03), record the mean, flash the screen white for 200 ms; save after every face, so an interrupted run resumes)

- [ ] **Step 1: Implement both modules**

Calibration starts when `tc_calib_map` reports a missing face, and also when BOOT (GPIO0) is held for 3 s on the idle screen.

- [ ] **Step 2: Build and flash; user checks**

Expected: on first boot with `minimal`-style faces, the screen asks for each face in turn; after the last one, a reboot goes straight past calibration; holding BOOT 3 s re-enters it.

- [ ] **Step 3: Commit**

```bash
git add firmware/
git commit -m "feat: store face calibration in NVS with a guided calibration mode"
```

---

### Task 12: Screen builder and screen manager

**Files:**
- Create: `firmware/components/ui/include/ui/screen.h`, `screen.c`, `widgets.c`, `include/ui/screen_manager.h`, `screen_manager.c`

**Interfaces:**
- Consumes: `tc_screen_cfg_t`, `tc_widget_cfg_t` (Task 7); `tc_template_parse`, `tc_template_render`, `tc_value_fn` (Task 6); `tc_asset_store_t`, `tc_asset_path` (Task 8).
- Produces:
  - `typedef struct tc_screen tc_screen_t;` (opaque)
  - `tc_screen_t *tc_screen_build(const tc_screen_cfg_t *cfg, const tc_config_t *config, const tc_asset_store_t *assets, float rotation_deg);` (one `lv_obj` screen; a root container rotated with `lv_obj_set_style_transform_rotation` in 0.1° units when `rotation_deg` ≠ 0)
  - `void tc_screen_refresh(tc_screen_t *s, tc_value_fn fn, void *ctx);` (re-renders bound labels only)
  - `void tc_screen_highlight(tc_screen_t *s, int sector);` (−1 clears; no-op without a `sector_ring`)
  - `void tc_screen_destroy(tc_screen_t *s);` (deletes the `lv_obj` tree, calls `lv_image_cache_drop` for each image path it loaded, frees the struct)
  - `void tc_ui_show(tc_screen_id_t id, const tc_config_t *config, const tc_asset_store_t *assets, float rotation_deg);` (destroys the shown screen first; at most one `tc_screen_t` exists at a time)
  - `void tc_ui_refresh(tc_value_fn fn, void *ctx);` `void tc_ui_highlight(int sector);`

Widget mapping: `label` → `lv_label` with the template rendered; `clock` → label bound to `{time.hm}`; `image` → `lv_image` with source `S:/assets/<sha>.bin`; `arc` → `lv_arc`, no knob, not clickable; `sector_ring` → one `lv_arc` per sector (count from the config's input settings, default 5), highlighted arc in the widget colour, others dim grey; `challenge` → empty container sized `w`×`h` (filled by step 3).

- [ ] **Step 1: Implement the modules**

- [ ] **Step 2: Build**

Run: `cd firmware && idf.py build`
Expected: `Project build complete`.

- [ ] **Step 3: Commit**

```bash
git add firmware/components/ui
git commit -m "feat: build LVGL screens from config with explicit teardown"
```

---

### Task 13: Engine loop and default config

**Files:**
- Create: `firmware/main/default_config.json`, `firmware/data/config/active.json`
- Modify: `firmware/main/main.c`, `firmware/main/CMakeLists.txt` (`EMBED_TXTFILES default_config.json`; `littlefs_create_partition_image(storage ../data FLASH_IN_PROJECT)`)
- Create: `firmware/components/board/include/board/sha256.h`, `sha256.c` (`bool board_sha256_hex(const uint8_t *data, size_t len, char out_hex[65]);` via mbedtls, used as the asset store's `tc_hash_fn`)

**Interfaces:**
- Consumes: everything above.
- Produces: the boot sequence and the 50 Hz loop.

Boot sequence: NVS init → mount LittleFS partition `storage` at `/storage` → `board_display_init`, `board_i2c_init`, `board_imu_init`, `board_touch_init` → `tc_config_store_load_active("/storage", …)`, or parse the embedded default when it returns NULL → load calibration; run `ui_calib_run` when a face is missing → show `idle`.

Loop (50 Hz): read accel → `tc_face_step` → when the stable face changes: home face → `tc_ui_show(TC_SCREEN_IDLE, …, 0)`; a visible face with an action, held for `arming_ms` → `tc_ui_show(TC_SCREEN_PRESET, …, view.rotation_deg)`; on the home face → `tc_tilt_step`, `tc_ui_highlight(sector)` while holding, and `ESP_LOGI` "sector chosen %d" when chosen. Labels refresh once a second through a value provider: `face.label`, `preset.label`, `preset.duration` (mm:ss) from the config; `time.hm` and the timer and alarm keys return false until steps 3 and 5.

`default_config.json` = `data/config/active.json` = home face, five timer faces (5, 10, 15, 25, 45 min, labels "5"…"45"), an `idle` screen with a clock and a `sector_ring`, and a `preset` screen showing `{preset.label}` large and `{preset.duration}` medium. Sector offset and mirror come from the Task 10 check.

- [ ] **Step 1: Implement**

- [ ] **Step 2: Build, flash; user checks the definition of done for this plan**

Expected:
1. Boots into the idle screen from `active.json`.
2. Laying it on a timer face for 2 s shows that face's preset screen, upright as seen from that face.
3. Carrying it across faces and putting it back on the home face shows idle with no preset screen in between.
4. On the home face, tilting toward a sector fills it and the monitor logs `sector chosen <k>` once per tilt.

- [ ] **Step 3: Commit**

```bash
git add firmware/
git commit -m "feat: run the config-driven engine loop with face presets and tilt sectors"
```

---

### Task 14: On-device self-test for leaks and quota

**Files:**
- Create: `firmware/main/selftest.h`, `firmware/main/selftest.c`
- Create: `firmware/main/selftest_a.json`, `firmware/main/selftest_b.json`, `firmware/main/selftest_c.json` (embedded)
- Modify: `firmware/main/main.c` (when `CONFIG_TC_SELFTEST` is set, run `tc_selftest_run()` after boot instead of the loop)

**Interfaces:**
- Consumes: `tc_ui_show`, `tc_config_store_apply`, `tc_asset_put`, `tc_asset_exists`, `tc_asset_used_bytes`, `board_sha256_hex`.
- Produces: `bool tc_selftest_run(void);` prints `SELFTEST PASS` or `SELFTEST FAIL: <test> <measured> <baseline>` per test, and a final `SELFTEST DONE pass=<n> fail=<n>`.
- Helper: `size_t tc_selftest_make_image(uint8_t *buf, size_t cap, uint16_t w, uint16_t h, uint16_t rgb565);` (an LVGL 9 binary image: `lv_image_header_t` with `LV_IMAGE_HEADER_MAGIC`, `LV_COLOR_FORMAT_RGB565`, stride `w*2`, then pixels)

Measurements: `heap_caps_get_free_size(MALLOC_CAP_INTERNAL)`, `heap_caps_get_free_size(MALLOC_CAP_SPIRAM)`, `esp_littlefs_info("storage", …)` used bytes. Baselines are taken after one warm-up pass. RAM tolerance 1024 bytes each; storage tolerance 8192 bytes (two LittleFS blocks of metadata).

Tests (the spec's four):
1. **Screen soak:** with `selftest_a.json` active (every screen populated, `idle` has a 240×240 image), show each of the 5 screens in turn, 500 rounds. RAM within tolerance.
2. **Config soak:** apply A, B, A, B … 50 times (A has image X, B has image Y), showing `idle` after each. RAM and storage within tolerance.
3. **Asset removal:** apply A (X), then B (Y), then C (no image). `tc_asset_exists(X)` is false, and storage is back to the value before X was put, within tolerance.
4. **Quota:** put assets until 2 MiB is reached, then one more → `TC_ASSET_QUOTA`, used bytes unchanged; GC afterwards.

- [ ] **Step 1: Implement**

- [ ] **Step 2: User runs the self-test**

```bash
cd firmware && idf.py menuconfig
```

Enable "Task companion → Run self-test at boot", then:

```bash
cd firmware && idf.py -p /dev/cu.wchusbserial<ID> flash monitor
```

Expected: four `SELFTEST PASS` lines and `SELFTEST DONE pass=4 fail=0`. A fail line gives the measured and baseline values; a leak is fixed at its cause, never by widening the tolerance.

- [ ] **Step 3: Commit**

```bash
git add firmware/main
git commit -m "test: add on-device soak, asset removal and quota self-tests"
```

---

### Task 15: Review and firmware README

**Files:**
- Create: `firmware/README.md` (toolchain line, build, flash, host tests, coverage, self-test, calibration, config file location and schema summary with a link to the spec)

- [ ] **Step 1: Run the full host suite with coverage** (Task 9, Step 4 command). Expected: all pass, ≥ 80%.
- [ ] **Step 2: Dispatch the code-reviewer agent** over `git diff main...HEAD -- firmware/`; fix every CRITICAL and HIGH finding, rerun Step 1.
- [ ] **Step 3: Write `firmware/README.md`.**
- [ ] **Step 4: Commit**

```bash
git add firmware/README.md
git commit -m "docs: add firmware README"
```
