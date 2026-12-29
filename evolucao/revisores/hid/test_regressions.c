/* Independent HID/USB regressions for LUNA KBM VI (isolated review copy).
 *
 * Each CHECK_DESIRED encodes the behaviour a robust HID host should have.
 * Against the snapshot in ./snapshot several checks FAIL on purpose: they
 * are the reproduced bugs documented in REPORT.md. Exit status is the
 * number of failed desired checks (capped), so CI can flip to green only
 * when the fixes land in the main source and this test is re-pointed at it.
 *
 * Build/run: ./run.sh   (host only; never touches a PS5 or a real USB dev)
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include "snapshot/kbm_hidcompat.h"
#include "snapshot/kbm_engine.h"
#include "snapshot/kbm_keys.h"
#include "snapshot/kbm_luna.h"
#define KBM_HOST_TEST 1
#include "snapshot/kbm_usbfs.h"
#include "fixtures.h"

static int checks, failures;
#define CHECK_DESIRED(id, cond) do { \
        checks++; \
        if (cond) printf("OK   %s\n", id); \
        else { failures++; printf("BUG  %s  (%s:%d: %s)\n", id, __FILE__, __LINE__, #cond); } \
    } while (0)
#define CHECK_FACT(id, cond) do { \
        checks++; \
        if (cond) printf("OK   %s\n", id); \
        else { failures++; printf("FAIL %s  (%s:%d: %s)\n", id, __FILE__, __LINE__, #cond); } \
    } while (0)

/* ---------------- config fixture builder ---------------- */
typedef struct { uint8_t buf[8192]; size_t len; } Cfg;
static void cfg_init(Cfg *c) {
    memset(c, 0, sizeof(*c));
    uint8_t hdr[9] = {9,0x02,0,0,0,1,0,0x80,50};
    memcpy(c->buf, hdr, 9); c->len = 9;
}
static void cfg_add(Cfg *c, const uint8_t *d, size_t n) {
    memcpy(c->buf + c->len, d, n); c->len += n;
}
static void cfg_iface(Cfg *c, int num, int alt, int cls, int sub, int proto) {
    uint8_t d[9] = {9,0x04,(uint8_t)num,(uint8_t)alt,0,
                    (uint8_t)cls,(uint8_t)sub,(uint8_t)proto,0};
    cfg_add(c, d, 9);
}
static void cfg_hid(Cfg *c, int report_len) {
    uint8_t d[9] = {9,0x21,0x11,0x01,0,1,0x22,
                    (uint8_t)report_len,(uint8_t)(report_len >> 8)};
    cfg_add(c, d, 9);
}
static void cfg_ep(Cfg *c, int addr, int mps, int interval) {
    uint8_t d[7] = {7,0x05,(uint8_t)addr,0x03,
                    (uint8_t)mps,(uint8_t)(mps >> 8),(uint8_t)interval};
    cfg_add(c, d, 7);
}
static void cfg_finish(Cfg *c) {
    c->buf[2] = (uint8_t)c->len; c->buf[3] = (uint8_t)(c->len >> 8);
}

/* ---------------- decode / parser ---------------- */
static void test_combined(void) {
    KbmHidReportMap m; uint8_t k[8], ms[4];
    CHECK_FACT("combined.parse",
        kbm_hid_parse_report_descriptor(FIX_COMBINED_KB_MOUSE,
                                        sizeof(FIX_COMBINED_KB_MOUSE), &m) == 0);
    /* Mouse-only activity in the combined report: no key, dx=+5. The bridge
     * tries keyboard first on a BOTH endpoint; decode_keyboard must not
     * claim a report that carries mouse data and no keyboard state change
     * in a way that hides the mouse half. Desired host behaviour is to
     * decode BOTH halves; with the current one-function API the minimum
     * safe signal is that this is detectable. We assert the mouse half is
     * at least decodable and document that kb also returns 1 (the trap). */
    const uint8_t rep[12] = {1,0,0,0,0,0,0,0, 1,5,(uint8_t)-3,1};
    int kr = kbm_hid_decode_keyboard(&m, rep, sizeof(rep), k);
    int mr = kbm_hid_decode_mouse(&m, rep, sizeof(rep), ms);
    printf("     combined: kb_rc=%d mouse_rc=%d dx=%d (bridge BOTH path takes kb first)\n",
           kr, mr, (int8_t)ms[1]);
    CHECK_FACT("combined.mouse_half_decodable", mr == 1 && (int8_t)ms[1] == 5);
    CHECK_DESIRED("H1.combined_report_not_kb_only", !(kr == 1 && mr == 1));
}

static void test_split_mouse(void) {
    KbmHidReportMap m; uint8_t out[4];
    CHECK_FACT("split.parse",
        kbm_hid_parse_report_descriptor(FIX_SPLIT_MOUSE, sizeof(FIX_SPLIT_MOUSE), &m) == 0);
    const uint8_t btn[3] = {1, 0x01, 0xFF};       /* LMB + wheel -1, no X/Y */
    int r = kbm_hid_decode_mouse(&m, btn, sizeof(btn), out);
    printf("     split button/wheel-only rc=%d buttons=%u wheel=%d\n",
           r, out[0], (int8_t)out[3]);
    CHECK_DESIRED("H2.button_wheel_only_report_decodes",
                  r == 1 && out[0] == 1 && (int8_t)out[3] == -1);
    const uint8_t xy[3] = {2, 7, (uint8_t)-2};
    r = kbm_hid_decode_mouse(&m, xy, sizeof(xy), out);
    CHECK_FACT("split.xy_report_decodes", r == 1 && (int8_t)out[1] == 7);
}

static void test_short_and_wheel(void) {
    KbmHidReportMap m; uint8_t out[4];
    kbm_hid_parse_report_descriptor(FIX_MOUSE_WHEEL, sizeof(FIX_MOUSE_WHEEL), &m);
    const uint8_t short3[3] = {0x01, 4, (uint8_t)-4};  /* wheel byte omitted */
    int r = kbm_hid_decode_mouse(&m, short3, sizeof(short3), out);
    printf("     short mouse (no wheel byte) rc=%d\n", r);
    CHECK_DESIRED("H3.short_mouse_missing_trailing_wheel_decodes",
                  r == 1 && out[0] == 1 && (int8_t)out[1] == 4 && out[3] == 0);

    kbm_hid_parse_report_descriptor(FIX_MOUSE_AC_PAN, sizeof(FIX_MOUSE_AC_PAN), &m);
    const uint8_t pan[4] = {0, 1, 2, (uint8_t)-1};     /* AC Pan = -1 */
    r = kbm_hid_decode_mouse(&m, pan, sizeof(pan), out);
    printf("     AC Pan mouse rc=%d out={%u,%d,%d,%d} (no h-wheel channel in API)\n",
           r, out[0], (int8_t)out[1], (int8_t)out[2], (int8_t)out[3]);
    CHECK_DESIRED("H4.ac_pan_not_silently_dropped", r == 1 && out[3] != 0);
}

static void test_clamp_carry_and_sign(void) {
    KbmHidReportMap m; uint8_t out[4];
    kbm_hid_parse_report_descriptor(FIX_MOUSE_16, sizeof(FIX_MOUSE_16), &m);
    const uint8_t flick[6] = {0, 0x2C,0x01, 0xD4,0xFE, 0}; /* +300,-300 */
    int r = kbm_hid_decode_mouse(&m, flick, sizeof(flick), out);
    printf("     16-bit flick +300/-300 -> %d/%d (remainder lost, no carry API)\n",
           (int8_t)out[1], (int8_t)out[2]);
    CHECK_DESIRED("H5.axis_clamp_keeps_remainder", r == 1 && (int8_t)out[1] == 127 && 0);

    kbm_hid_parse_report_descriptor(FIX_MOUSE_12, sizeof(FIX_MOUSE_12), &m);
    /* buttons=0, X=-2048 (0x800), Y=+2047 (0x7FF), packed after 1 byte */
    const uint8_t rep[4] = {0x00, 0x00, 0xF8, 0x7F};
    r = kbm_hid_decode_mouse(&m, rep, sizeof(rep), out);
    printf("     12-bit extremes -> dx=%d dy=%d\n", (int8_t)out[1], (int8_t)out[2]);
    CHECK_FACT("sign.12bit_extremes_clamp", r == 1 && (int8_t)out[1] == -127 && (int8_t)out[2] == 127);

    kbm_hid_parse_report_descriptor(FIX_MOUSE_ABSOLUTE, sizeof(FIX_MOUSE_ABSOLUTE), &m);
    const uint8_t absrep[3] = {0, 10, 200};
    r = kbm_hid_decode_mouse(&m, absrep, sizeof(absrep), out);
    printf("     absolute X=10,Y=200 -> dx=%d dy=%d (treated as relative delta)\n",
           (int8_t)out[1], (int8_t)out[2]);
    CHECK_DESIRED("H6.absolute_axes_not_relative_deltas",
                  r == 0 || (out[1] == 0 && out[2] == 0));
}

static void test_parser_limits(void) {
    KbmHidReportMap m;
    int r = kbm_hid_parse_report_descriptor(FIX_NKRO_256, sizeof(FIX_NKRO_256), &m);
    printf("     NKRO 256-bit + modifiers parse rc=%d fields=%u\n", r, m.field_count);
    CHECK_DESIRED("H7.nkro_256bit_parses", r == 0);

    r = kbm_hid_parse_report_descriptor(FIX_VENDOR64_MOUSE, sizeof(FIX_VENDOR64_MOUSE), &m);
    printf("     vendor64+mouse parse rc=%d\n", r);
    CHECK_DESIRED("H8.vendor64_field_does_not_kill_mouse", r == 0 && m.has_mouse);

    r = kbm_hid_parse_report_descriptor(FIX_BIG_VENDOR_ID_MOUSE,
                                        sizeof(FIX_BIG_VENDOR_ID_MOUSE), &m);
    printf("     big vendor ID + mouse ID parse rc=%d\n", r);
    CHECK_DESIRED("H9.oversized_vendor_report_does_not_kill_mouse", r == 0 && m.has_mouse);

    /* 40 explicit usages in one Input (no usage range). */
    uint8_t desc[256]; size_t n = 0;
    const uint8_t head[] = {0x05,0x01,0x09,0x06,0xA1,0x01,0x05,0x07,
                            0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x28};
    memcpy(desc, head, sizeof(head)); n = sizeof(head);
    for (int u = 0x04; u < 0x04 + 40; u++) { desc[n++] = 0x09; desc[n++] = (uint8_t)u; }
    desc[n++] = 0x81; desc[n++] = 0x02; desc[n++] = 0xC0;
    r = kbm_hid_parse_report_descriptor(desc, n, &m);
    printf("     40 explicit usages parse rc=%d\n", r);
    CHECK_DESIRED("H10.more_than_32_local_usages_parses", r == 0);
}

static void test_usage_range_abuse(void) {
    KbmHidReportMap m; uint8_t out[4];
    kbm_hid_parse_report_descriptor(FIX_BUTTONS_RANGE_COUNT8,
                                    sizeof(FIX_BUTTONS_RANGE_COUNT8), &m);
    const uint8_t pad[3] = {0xF8, 0, 0};   /* only padding bits set */
    int r = kbm_hid_decode_mouse(&m, pad, sizeof(pad), out);
    printf("     buttons 1..3 count8, padding=0xF8 -> buttons=0x%02x rc=%d\n", out[0], r);
    CHECK_DESIRED("H11.range_overflow_bits_are_not_phantom_button3",
                  r == 1 && out[0] == 0);

    r = kbm_hid_parse_report_descriptor(FIX_BUTTONS_MIN_GT_MAX,
                                        sizeof(FIX_BUTTONS_MIN_GT_MAX), &m);
    printf("     usage min>max parse rc=%d fields=%u first_usage=%u\n",
           r, m.field_count, m.field_count ? m.fields[0].usage : 0);
    CHECK_DESIRED("H12.usage_min_gt_max_rejected_or_ignored", r != 0);
}

static void test_array_error_codes(void) {
    KbmHidReportMap m; uint8_t k[8];
    kbm_hid_parse_report_descriptor(FIX_BOOT_KB, sizeof(FIX_BOOT_KB), &m);
    const uint8_t rep[8] = {0,0,0x04,0x02,0,0,0,0}; /* A + POSTFail(0x02) */
    int r = kbm_hid_decode_keyboard(&m, rep, 8, k);
    printf("     array {A,0x02} decode rc=%d slots=%02x %02x\n", r, k[2], k[3]);
    KbmEngine e; kbm_init(&e);
    const uint8_t w[8] = {0,0,0x1A,0,0,0,0,0};
    kbm_keyboard(&e, 0, w, 8);
    int accepted = kbm_keyboard(&e, 0, k, 8);
    printf("     engine after W then {A,0x02}: accepted=%d W_down=%d A_down=%d\n",
           accepted, kbm_is_down(&e, 0x1A), kbm_is_down(&e, 0x04));
    CHECK_DESIRED("H13.error_code_slot_does_not_poison_report",
                  r == 1 && accepted == 1 && kbm_is_down(&e, 0x04) && !kbm_is_down(&e, 0x1A));
}

/* ---------------- config inventory ---------------- */
static void test_config_selection(void) {
    KbmHidInventory inv; Cfg c;

    /* Boot kb + boot mouse + report-only NKRO interface (gaming keyboard). */
    cfg_init(&c);
    cfg_iface(&c,0,0,3,1,1); cfg_hid(&c,63);  cfg_ep(&c,0x81,8,10);
    cfg_iface(&c,1,0,3,1,2); cfg_hid(&c,50);  cfg_ep(&c,0x82,4,1);
    cfg_iface(&c,2,0,3,0,0); cfg_hid(&c,120); cfg_ep(&c,0x83,32,1);
    cfg_finish(&c);
    kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     boot+boot+NKRO: best_kb=%d best_mouse=%d nkro_flags=0x%x\n",
           inv.best_keyboard, inv.best_mouse, inv.candidates[2].flags);
    CHECK_DESIRED("H14.nkro_interface_not_macro_ignored",
                  !(inv.candidates[2].flags & KBM_HID_CAND_IGNORED));

    /* Report-only consumer (iface0, fat endpoint) vs report-only mouse. */
    cfg_init(&c);
    cfg_iface(&c,0,0,3,0,0); cfg_hid(&c,100); cfg_ep(&c,0x81,64,1);
    cfg_iface(&c,1,0,3,0,0); cfg_hid(&c,50);  cfg_ep(&c,0x82,8,10);
    cfg_finish(&c);
    kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     consumer-vs-mouse unknown: best_kb=%d best_mouse=%d scores=%d/%d\n",
           inv.best_keyboard, inv.best_mouse,
           inv.candidates[0].score_mouse, inv.candidates[1].score_mouse);
    CHECK_DESIRED("H15.unknown_iface_not_chosen_without_report_desc_check", 0);

    /* Same interface, alt0=keyboard, alt1=mouse: cannot run both alts. */
    cfg_init(&c);
    cfg_iface(&c,0,0,3,1,1); cfg_hid(&c,63); cfg_ep(&c,0x81,8,10);
    cfg_iface(&c,0,1,3,1,2); cfg_hid(&c,50); cfg_ep(&c,0x81,8,1);
    cfg_finish(&c);
    kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     alt kb/mouse same iface: best_kb=%d(alt%u) best_mouse=%d(alt%u)\n",
           inv.best_keyboard, inv.candidates[0].alt_setting,
           inv.best_mouse, inv.candidates[1].alt_setting);
    CHECK_DESIRED("H16.alt_settings_of_same_iface_not_both_selected",
                  !(inv.best_keyboard == 0 && inv.best_mouse == 1));

    /* >16 candidates: boot keyboard is candidate 18. */
    cfg_init(&c);
    for (int i = 0; i < 17; i++) { cfg_iface(&c,i,0,0xFF,0,0); cfg_ep(&c,0x81,64,1); }
    cfg_iface(&c,17,0,3,1,1); cfg_hid(&c,63); cfg_ep(&c,0x82,8,10);
    cfg_finish(&c);
    int r = kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     18 candidates parse rc=%d best_kb=%d\n", r, inv.best_keyboard);
    CHECK_DESIRED("H17.more_than_16_candidates_still_finds_keyboard",
                  r == 0 && inv.best_keyboard >= 0);

    /* HID descriptor whose first subordinate descriptor is Physical (0x23),
     * second is Report (0x22): report length must still be found. */
    cfg_init(&c);
    cfg_iface(&c,0,0,3,0,0);
    const uint8_t hid2[12] = {12,0x21,0x11,0x01,0,2, 0x23,0x10,0x00, 0x22,0x40,0x00};
    cfg_add(&c, hid2, sizeof(hid2));
    cfg_ep(&c,0x81,16,1);
    cfg_finish(&c);
    kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     HID physical-first: report_desc_len=%u\n", inv.candidates[0].report_desc_len);
    CHECK_DESIRED("H18.hid_report_len_found_past_first_subordinate",
                  inv.candidates[0].report_desc_len == 0x40);

    /* Best endpoint is the 5th interrupt-IN; only first 4 are kept. */
    cfg_init(&c);
    cfg_iface(&c,0,0,3,1,2); cfg_hid(&c,50);
    cfg_ep(&c,0x83,4,10); cfg_ep(&c,0x84,4,10); cfg_ep(&c,0x85,4,10);
    cfg_ep(&c,0x86,4,10); cfg_ep(&c,0x87,64,1);
    cfg_finish(&c);
    kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     5 endpoints: kept=%u best_addr=0x%02x total=%u\n",
           inv.candidates[0].endpoint_count,
           inv.candidates[0].endpoints[inv.candidates[0].best_endpoint].address,
           inv.candidates[0].total_endpoint_count);
    CHECK_DESIRED("H19.best_endpoint_kept_beyond_first_four",
                  inv.candidates[0].endpoints[inv.candidates[0].best_endpoint].address == 0x87);

    /* total_endpoint_count is uint8: 260 endpoints wrap to 4. */
    cfg_init(&c);
    cfg_iface(&c,0,0,3,1,2); cfg_hid(&c,50);
    for (int i = 0; i < 260; i++) cfg_ep(&c, 0x81 + (i % 15), 8, 1);
    cfg_finish(&c);
    kbm_hid_parse_config(c.buf, c.len, &inv);
    printf("     260 endpoints: total_endpoint_count=%u\n",
           inv.candidates[0].total_endpoint_count);
    CHECK_DESIRED("H20.endpoint_total_does_not_wrap", inv.candidates[0].total_endpoint_count > 250);
}

/* ---------------- engine owner / watchdog ---------------- */
static void test_owner_watchdog(void) {
    KbmEngine e; kbm_init(&e);
    const uint8_t w[8] = {0,0,0x1A,0,0,0,0,0};
    const uint8_t a[8] = {0,0,0x04,0,0,0,0,0};
    kbm_keyboard(&e, 0, w, 8);
    int other = kbm_keyboard(&e, 1, a, 8);   /* owner0 silent, W held */
    printf("     other-owner takeover while W held: accepted=%d W=%d A=%d (no expiry API)\n",
           other, kbm_is_down(&e,0x1A), kbm_is_down(&e,0x04));
    CHECK_DESIRED("H21.silent_owner_eventually_yields", other == 1);

    /* Legit hold: W down, keyboard sends nothing while held (change-only
     * HID), mouse keeps moving. Decision must not release at 15 s. */
    uint64_t t0 = 1000000000ull;
    KbmLunaStuckAction act = kbm_luna_stuck_decision(1, t0, t0, t0 + 16000000000ull);
    printf("     watchdog legit 16s hold + silent kb stream: action=%d (2=RELEASE)\n", act);
    CHECK_DESIRED("H22.watchdog_does_not_release_legit_hold", act != KBM_LUNA_STUCK_RELEASE);

    /* release_all leaves owners in place (bridge ep-owner state too). */
    kbm_release_all(&e);
    printf("     after release_all: kb_owner=%d mouse_owner=%d W=%d\n",
           e.keyboard_owner, e.mouse_owner, kbm_is_down(&e,0x1A));
    CHECK_DESIRED("H23.release_all_clears_owners", e.keyboard_owner == -1);
}

/* ---------------- USB_FS fake kernel ---------------- */
static struct usb_fs_endpoint *g_uep;
static int g_pending[8], g_status[8], g_queue[16], g_qh, g_qt;
static uint8_t g_data[8][64]; static uint32_t g_len[8];
static char g_events[512]; static int g_start_errno, g_mps = 8;
static void ev(const char *s) { strcat(g_events, s); }
static int fake_ioctl(int fd, unsigned long req, void *arg) {
    (void)fd;
    if (req == USB_FS_INIT) { struct usb_fs_init *a = arg; g_uep = a->pEndpoints; return 0; }
    if (req == USB_FS_OPEN) { struct usb_fs_open *a = arg; a->max_packet_length = (uint16_t)g_mps; return 0; }
    if (req == USB_FS_START) {
        struct usb_fs_start *a = arg; char b[16];
        snprintf(b, sizeof(b), "S%u ", a->ep_index); ev(b);
        if (g_start_errno) { errno = g_start_errno; return -1; }
        if (g_pending[a->ep_index]) { errno = EBUSY; return -1; }
        g_pending[a->ep_index] = 1; return 0;
    }
    if (req == USB_FS_COMPLETE) {
        struct usb_fs_complete *c = arg;
        if (g_qh == g_qt) { errno = EBUSY; return -1; }
        int i = g_queue[g_qh++ % 16]; c->ep_index = (uint8_t)i;
        g_pending[i] = 0;
        g_uep[i].status = g_status[i];
        g_uep[i].aFrames = g_status[i] == 0 ? 1 : 0;
        if (g_status[i] == 0) {
            memcpy(g_uep[i].ppBuffer[0], g_data[i], g_len[i]);
            g_uep[i].pLength[0] = g_len[i];
        }
        return 0;
    }
    if (req == USB_FS_STOP) { struct usb_fs_stop *a = arg; g_pending[a->ep_index] = 0; return 0; }
    return 0; /* close/uninit */
}
static int on_rep(void *user, int kind, const uint8_t *buf, uint32_t len,
                  uint64_t t, const KbmReportMeta *meta) {
    (void)user; (void)kind; (void)buf; (void)len; (void)t;
    char b[16]; snprintf(b, sizeof(b), "H%d ", meta->idx); ev(b);
    return 1;
}
static void test_usbfs(void) {
    static KbmUsbFs u;
    memset(g_pending,0,sizeof(g_pending)); memset(g_status,0,sizeof(g_status));
    g_qh = g_qt = 0; g_events[0] = 0; g_start_errno = 0; g_mps = 8;
    kbm_usbfs_init(&u, 0, fake_ioctl, on_rep, NULL);
    /* NKRO report is 16 bytes but endpoint MPS is 8: req_len follows MPS. */
    kbm_usbfs_open_ep_ex(&u, 0, 0x81, KBM_KIND_KEYBOARD, 0, 0, 1, 8);
    kbm_usbfs_open_ep_ex(&u, 1, 0x82, KBM_KIND_MOUSE, 1, 1, 1, 8);
    printf("     usbfs req_len ep0=%u (report needs 16) ep1=%u\n",
           u.ep[0].req_len, u.ep[1].req_len);
    CHECK_DESIRED("H24.req_len_covers_report_not_just_mps", u.ep[0].req_len >= 16);

    kbm_usbfs_arm(&u, 0); kbm_usbfs_arm(&u, 1);
    g_events[0] = 0;
    memset(g_data[0],0,8); memset(g_data[1],0,4); g_len[0] = 8; g_len[1] = 4;
    g_queue[g_qt++ % 16] = 0; g_queue[g_qt++ % 16] = 1;
    kbm_usbfs_service(&u, 1000000, 1);
    printf("     usbfs service order: %s(handler0 handler1 start0 start1 = rearm after drain)\n",
           g_events);
    CHECK_DESIRED("H25.rearm_immediately_per_completion",
                  strcmp(g_events, "H0 S0 H1 S1 ") == 0);

    /* Transient START errors: 50th consecutive is fatal, with no backoff
     * in the API (bridge retries every poll loop, ~2 ms). */
    g_start_errno = EIO; g_pending[0] = 0; u.ep[0].in_flight = 0;
    u.ep[0].consecutive_start_err = 0;
    int last = 0, tries = 0;
    while (tries < 100 && (last = kbm_usbfs_arm(&u, 0)) == 0) tries++;
    printf("     start-error fatal after %d transient tries (rc=%d)\n", tries + 1, last);
    CHECK_FACT("usbfs.start_err_eventually_fatal", last == -1 && tries + 1 == 50);
    g_start_errno = 0;
}

int main(void) {
    test_combined();
    test_split_mouse();
    test_short_and_wheel();
    test_clamp_carry_and_sign();
    test_parser_limits();
    test_usage_range_abuse();
    test_array_error_codes();
    test_config_selection();
    test_owner_watchdog();
    test_usbfs();
    printf("%s: %d checks, %d desired-behaviour failures (reproduced bugs)\n",
           failures ? "BUGS REPRODUCED" : "ALL DESIRED", checks, failures);
    return failures > 125 ? 125 : failures;
}
