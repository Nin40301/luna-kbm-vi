/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI — HID compatibility layer (pure C11, no OS/USB dependencies).
 *
 * Purpose: make real-world keyboards/mice usable even when they are not plain
 * boot-protocol devices: wireless receivers, composite devices with vendor /
 * macro interfaces, report-protocol-only interfaces, alternate settings,
 * multiple interrupt endpoints, NKRO keyboards and mice whose axes are
 * 12/16-bit or carry a report ID.
 *
 * Typical integration flow:
 *   1. kbm_hid_parse_config() on the raw USB configuration descriptor to get
 *      an inventory of interface candidates, scored for keyboard/mouse use.
 *      inventory.best_keyboard / best_mouse index into inventory.candidates
 *      (-1 when absent). They may be the same candidate (single-interface
 *      receiver speaking report protocol with report IDs).
 *   2. For the chosen interface(s), fetch the HID report descriptor
 *      (candidate.report_desc_len bytes) and kbm_hid_parse_report_descriptor()
 *      it into a KbmHidReportMap. Boot-protocol interfaces may skip this and
 *      keep using their fixed 8/4-byte reports.
 *   3. Feed each interrupt-IN report to kbm_hid_decode_keyboard() /
 *      kbm_hid_decode_mouse() to obtain a normalized boot report:
 *        keyboard: 8 bytes [modifiers, 0, key1..key6]  (usage page 0x07)
 *        mouse:    4 bytes [buttons, dx, dy, wheel]    (dx/dy/wheel int8)
 *      Decode returns 1 when the report was decoded, 0 when it is not a
 *      report for that function (e.g. report-ID mismatch on a shared
 *      interface), and a negative KBM_HID_ERR_* on bad/truncated input.
 *
 * All parsers are bounds-checked and allocation-free; descriptor sizes and
 * field counts are capped (see limits below) so hostile/broken descriptors
 * fail cleanly instead of overflowing.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* ---- limits ------------------------------------------------------------ */
#define KBM_HID_MAX_CANDIDATES   32   /* interface alt-settings per config */
#define KBM_HID_MAX_ENDPOINTS     4   /* interrupt-IN endpoints kept each  */
/* v50: doubled from 384/64/4096 — composite gamer descriptors and
 * long NKRO/MMO reports were rejected or truncated (kbm_v50.h). */
#define KBM_HID_MAX_FIELDS      768   /* expanded input fields per map     */
#define KBM_HID_MAX_REPORT_BYTES 128  /* largest input report (incl. ID)   */
#define KBM_HID_MAX_DESC_BYTES 8192   /* largest report descriptor parsed  */

/* ---- return codes ------------------------------------------------------ */
/* Parsers return KBM_HID_OK (0) or a negative error. Decoders return 1 on
 * success, 0 for "not this function's report", or a negative error. */
#define KBM_HID_OK            0
#define KBM_HID_ERR_ARG      (-1)  /* NULL pointer / zero length          */
#define KBM_HID_ERR_TRUNCATED (-2) /* descriptor or report ends early     */
#define KBM_HID_ERR_INVALID  (-3)  /* structurally invalid descriptor     */
#define KBM_HID_ERR_TOO_MANY (-4)  /* exceeds one of the limits above     */
#define KBM_HID_ERR_OVERFLOW (-5)  /* bit offsets/sizes overflow          */

/* ---- config-descriptor inventory --------------------------------------- */

typedef enum {
    KBM_HID_KIND_UNKNOWN  = 0, /* HID, protocol 0: needs report descriptor */
    KBM_HID_KIND_KEYBOARD = 1,
    KBM_HID_KIND_MOUSE    = 2,
    KBM_HID_KIND_VENDOR   = 3, /* vendor-specific class (often macro)      */
    KBM_HID_KIND_OTHER    = 4  /* non-HID, non-vendor class                */
} KbmHidKind;

/* KbmHidCandidate.flags */
#define KBM_HID_CAND_BOOT          0x0001u /* boot subclass+protocol        */
#define KBM_HID_CAND_REPORT_ONLY   0x0002u /* must use report protocol      */
#define KBM_HID_CAND_HAS_EP        0x0004u /* has interrupt-IN endpoint     */
#define KBM_HID_CAND_MULTI_EP      0x0008u /* >1 interrupt-IN endpoint      */
#define KBM_HID_CAND_ALT           0x0010u /* alternate setting (alt > 0)   */
#define KBM_HID_CAND_IGNORED       0x0020u /* vendor/macro: useful iface won*/
#define KBM_HID_CAND_MACRO_SUSPECT 0x0040u /* extra HID iface, likely macro */
#define KBM_HID_CAND_SELECTED_KB   0x0080u /* inventory.best_keyboard       */
#define KBM_HID_CAND_SELECTED_MS   0x0100u /* inventory.best_mouse          */

typedef struct {
    uint8_t  address;     /* bEndpointAddress (bit7 = IN)                 */
    uint16_t max_packet;  /* wMaxPacketSize payload bits (0x7FF mask)     */
    uint8_t  interval;    /* bInterval                                    */
} KbmHidEndpoint;

typedef struct {
    uint8_t  interface_number;
    uint8_t  alt_setting;
    uint8_t  interface_class;    /* bInterfaceClass    (0x03 = HID) */
    uint8_t  interface_subclass; /* bInterfaceSubClass (0x01 = boot)*/
    uint8_t  interface_protocol; /* bInterfaceProtocol (1=kb, 2=ms) */
    uint8_t  kind;               /* KbmHidKind                      */
    uint16_t flags;              /* KBM_HID_CAND_*                  */
    uint16_t report_desc_len;    /* from HID descriptor, 0 if none  */
    uint8_t  endpoint_count;     /* interrupt-IN endpoints stored   */
    uint16_t total_endpoint_count; /* all endpoints seen on this alt */
    int8_t   best_endpoint;      /* index into endpoints[], -1 none */
    KbmHidEndpoint endpoints[KBM_HID_MAX_ENDPOINTS];
    int      score;              /* max(score_keyboard, score_mouse)*/
    int      score_keyboard;     /* 0..~120, higher is better       */
    int      score_mouse;
} KbmHidCandidate;

/* KbmHidInventory.flags */
#define KBM_HID_INV_COMPOSITE        0x0001u /* >1 useful interface number */
#define KBM_HID_INV_SINGLE_RECEIVER  0x0002u /* kb+mouse from this device  */
#define KBM_HID_INV_SINGLE_INTERFACE 0x0004u /* kb+mouse on same candidate */

typedef struct {
    uint8_t candidate_count;
    int8_t  best_keyboard;  /* index into candidates[], -1 if none */
    int8_t  best_mouse;     /* index into candidates[], -1 if none */
    uint16_t flags;         /* KBM_HID_INV_*                       */
    uint8_t useful_count;   /* non-ignored, selectable candidates  */
    uint8_t ignored_count;  /* vendor/macro/other marked ignored   */
    KbmHidCandidate candidates[KBM_HID_MAX_CANDIDATES];
} KbmHidInventory;

/* Parse a raw USB configuration descriptor (starting at the 0x02 descriptor)
 * into an inventory of interface candidates with keyboard/mouse scores.
 *
 * Scoring, briefly: boot keyboard/mouse interfaces score highest, report-only
 * HID interfaces score mid (they can be either function until their report
 * descriptor is read), vendor/other classes score near zero. An interrupt-IN
 * endpoint, a sufficient max-packet size, a short interval and a present
 * report-descriptor length add points; alternate settings lose a few points
 * so alt 0 wins when usable, but an alt setting with the only usable endpoint
 * still wins (alt fallback). When a useful HID interface exists, vendor
 * interfaces and surplus report-only HID interfaces (macro suspects) are
 * flagged KBM_HID_CAND_IGNORED and never selected. A candidate needs an
 * interrupt-IN endpoint and score >= 40 to be selectable as best_*. */
int kbm_hid_parse_config(const uint8_t *raw, size_t len, KbmHidInventory *out);

/* ---- HID report descriptor map ----------------------------------------- */

/* KbmHidField.flags */
#define KBM_HID_FIELD_ARRAY    0x01u /* array of values (e.g. key array) */
#define KBM_HID_FIELD_VARIABLE 0x02u /* one bitfield element per usage   */
#define KBM_HID_FIELD_RELATIVE 0x04u /* relative (mouse axes/wheel)      */
#define KBM_HID_FIELD_SIGNED   0x08u /* logical minimum < 0              */
#define KBM_HID_FIELD_RANGE    0x10u /* usage_min..usage_max is valid    */

typedef struct {
    uint8_t  report_id;    /* 0 when the device uses no report IDs      */
    uint16_t usage_page;
    uint16_t usage;        /* single usage (variable fields)            */
    uint16_t usage_min;    /* valid when KBM_HID_FIELD_RANGE            */
    uint16_t usage_max;
    uint16_t bit_offset;   /* within the report, excluding report ID    */
    uint8_t  bit_size;     /* bits per element (1..32 for data fields)  */
    uint16_t report_count; /* elements (array fields keep count > 1)    */
    uint8_t  flags;        /* KBM_HID_FIELD_*                           */
    int32_t  logical_min;
    int32_t  logical_max;
} KbmHidField;

/* v43: LED output fields (usage page 0x08) proven by the descriptor.
 * Only the first LED output report is recorded (the one a keyboard
 * uses for Caps/Num/Scroll); bit_offset excludes the report-ID byte,
 * matching the SET_REPORT data stage after the ID byte. */
#define KBM_HID_MAX_LED_FIELDS 8
typedef struct {
    uint8_t  report_id;    /* output report ID, 0 = none                */
    uint16_t usage;        /* page 0x08: 1 Num, 2 Caps, 3 Scroll, ...   */
    uint16_t bit_offset;   /* within the output report, excl. ID byte   */
    uint8_t  bit_size;
} KbmHidLedField;

typedef struct {
    uint16_t field_count;
    uint8_t  has_report_id;  /* input reports start with a report ID byte */
    uint8_t  has_keyboard;   /* page 0x07 fields / keyboard collection    */
    uint8_t  has_mouse;      /* X/Y fields / mouse collection             */
    uint8_t  has_consumer;   /* v42: page 0x0C fields (excl. AC Pan)      */
    uint16_t max_input_bytes;/* largest input report, including ID byte   */
    KbmHidField fields[KBM_HID_MAX_FIELDS];
    uint8_t  has_leds;       /* v43: LED output fields recorded below     */
    uint8_t  led_count;
    uint8_t  led_report_id;  /* output report carrying the LEDs           */
    uint16_t led_output_bytes;/* that report's size, excl. ID byte        */
    KbmHidLedField leds[KBM_HID_MAX_LED_FIELDS];
} KbmHidReportMap;

/* Parse a HID report descriptor (short items; long items are skipped safely).
 * Tracks global usage page / logical range / report size / report count /
 * report ID (with Push/Pop), local usages and usage min/max, collections and
 * Input main items. Variable inputs are expanded to one field per element
 * (so NKRO bitmaps and button bits decode directly); array inputs stay a
 * single field with report_count elements. Constant (padding) inputs advance
 * the bit offset but produce no field. Output/Feature items are validated
 * for truncation but do not affect input offsets. Mixing report-ID and
 * no-ID input reports, unbalanced collections, zero report size/count on an
 * Input, and anything past the limits above are rejected. */
int kbm_hid_parse_report_descriptor(const uint8_t *raw, size_t len,
                                    KbmHidReportMap *out);

/* ---- report decoding ---------------------------------------------------- */

/* Decode an input report into a normalized 8-byte boot keyboard report:
 * out = [modifiers (E0..E7 bits), 0, key1..key6] with usage-page-0x07 key
 * codes. Handles modifier bitfields, key arrays and NKRO bitmaps (variable
 * 1-bit usages); duplicates are removed, modifiers found inside an array are
 * folded into the modifier byte, an ErrorRollOver (0x01) array value fills
 * all six slots with 0x01, and more than six simultaneous keys keep the
 * first six in descriptor order. Returns 1 decoded, 0 not a keyboard report
 * (report-ID mismatch / no keyboard fields), <0 on truncated/bad input. */
int kbm_hid_decode_keyboard(const KbmHidReportMap *map, const uint8_t *report,
                            size_t len, uint8_t out[8]);

/* v41 NKRO full key set: up to 32 simultaneous keys, no 6-key cut.
 * total = distinct keys seen before the 32 cap; truncated = total>32. */
#define KBM_HID_MAX_KEYS 32
typedef struct {
    uint8_t modifiers;
    uint8_t keys[KBM_HID_MAX_KEYS];
    int count;
    int total;
    int rollover;
    int truncated;
} KbmHidKeyboardState;
int kbm_hid_decode_keyboard_full(const KbmHidReportMap *map,
                                 const uint8_t *report, size_t len,
                                 KbmHidKeyboardState *out);
int kbm_hid_decode_both_full_i32(const KbmHidReportMap *map,
                                 const uint8_t *report, size_t len,
                                 KbmHidKeyboardState *kb, uint8_t *buttons,
                                 int32_t *dx, int32_t *dy, int32_t *wheel,
                                 int32_t *hwheel);

/* Decode an input report into a normalized 4-byte boot mouse report:
 * out = [buttons (page 0x09 usages 1..8), dx, dy, wheel] where dx/dy/wheel
 * come from page 0x01 usages 0x30/0x31/0x38, are sign-extended from their
 * declared size (8/12/16/... bits, signed logical range or relative flag)
 * and clamped to [-127, 127]. Missing wheel decodes as 0. Returns 1 decoded,
 * 0 not a mouse report (report-ID mismatch / no X/Y fields), <0 on
 * truncated/bad input. */
int kbm_hid_decode_mouse(const KbmHidReportMap *map, const uint8_t *report,
                         size_t len, uint8_t out[4]);

/* Proposed: stateful mouse decode with axis carry + horizontal wheel.
 * carry_* keep the clamped remainder for the next report; hwheel receives
 * Consumer AC Pan (0x0C/0x0238) instead of it being dropped. */
typedef struct { int32_t carry_x, carry_y, carry_wheel, carry_hwheel; } KbmHidMouseState;
int kbm_hid_decode_mouse_ex(const KbmHidReportMap *map, const uint8_t *report,
                            size_t len, uint8_t out[4], int8_t *hwheel,
                            KbmHidMouseState *state);
/* Proposed: decode both halves of a combined kb+mouse report.
 * Returns bitmask: 1 = keyboard half present, 2 = mouse half present,
 * 0 = neither, <0 = error. Bridge must apply both halves. */
int kbm_hid_decode_both(const KbmHidReportMap *map, const uint8_t *report,
                        size_t len, uint8_t kb_out[8], uint8_t mouse_out[4],
                        int8_t *hwheel, KbmHidMouseState *state);
/* v21 int32 mouse decode: full 12/16-bit deltas, no int8 clamp and no
 * carry remainder that would leak as ghost motion on the next report. */
int kbm_hid_decode_mouse_i32(const KbmHidReportMap *map, const uint8_t *report,
                             size_t len, uint8_t *buttons, int32_t *dx,
                             int32_t *dy, int32_t *wheel, int32_t *hwheel);
int kbm_hid_decode_both_i32(const KbmHidReportMap *map, const uint8_t *report,
                            size_t len, uint8_t kb_out[8], uint8_t *buttons,
                            int32_t *dx, int32_t *dy, int32_t *wheel,
                            int32_t *hwheel);

/* v22: widest declared X/Y axis widths; 1 when both axes are decodable. */
int kbm_hid_mouse_xy_bits(const KbmHidReportMap *map, int *bits_x, int *bits_y);
/* v22: 1 = prefer Report Protocol for this mouse interface (descriptor
 * valid with X/Y axes), 0 = safe Boot fallback. shared_iface = the same
 * interface also carries the keyboard (then the map must carry it too). */
int kbm_hid_choose_mouse_protocol(const KbmHidCandidate *cand,
                                  const KbmHidReportMap *map, int map_ok,
                                  int shared_iface);
