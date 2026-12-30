/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v43 — HID amplo: LEDs Caps/Num/Scroll sincronizados
 * (roadmap v41–50; pesquisa HID P1 item 8).
 *
 * Until v42 the LUNA never sent an LED output report: the physical
 * Caps/Num/Scroll LEDs kept whatever state the PS5 driver left, so
 * on ABNT2/60% keyboards the LED lied about the lock state and the
 * user had no way to know it. v43 tracks the lock state in the
 * bridge (edge-triggered, PC defaults: Num on, Caps/Scroll off),
 * pushes it to the keyboard on capture, and re-pushes on every
 * toggle via HID SET_REPORT (Output). The report bytes come from
 * the descriptor's LED output fields (usage page 0x08) when the
 * report map proves them, else from the boot-protocol LED byte
 * (Num=bit0, Caps=bit1, Scroll=bit2) on a boot keyboard interface.
 *
 * Pure helpers, host-testable, no allocation.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_hidcompat.h"

/* Lock key usages (page 0x07) and down-mask bits. */
#define KBM_V43_KEY_CAPS    0x39
#define KBM_V43_KEY_SCROLL  0x47
#define KBM_V43_KEY_NUM     0x53
#define KBM_V43_DOWN_CAPS   0x01u
#define KBM_V43_DOWN_NUM    0x02u
#define KBM_V43_DOWN_SCROLL 0x04u

/* LED usages (page 0x08). */
#define KBM_V43_LED_NUM     0x01
#define KBM_V43_LED_CAPS    0x02
#define KBM_V43_LED_SCROLL  0x03
#define KBM_V43_LED_COMPOSE 0x04
#define KBM_V43_LED_KANA    0x05

typedef struct {
    int caps;          /* lock state owned by the bridge */
    int num;
    int scroll;
    unsigned prev_down; /* KBM_V43_DOWN_* held in the last report */
} KbmV43LockState;

/* PC defaults: Num on, Caps/Scroll off, nothing held. The bridge
 * pushes this to the keyboard on capture so the physical LEDs
 * start from a known state instead of the PS5 driver's leftover. */
void kbm_v43_lock_init(KbmV43LockState *st);

/* Feed the lock keys currently down (KBM_V43_DOWN_* mask from one
 * keyboard report). Toggles on the rising edge only: holding Caps
 * (or a repeated report) never re-toggles. Returns the mask of
 * locks that changed (same bit layout), 0 = nothing to push. */
unsigned kbm_v43_lock_feed(KbmV43LockState *st, unsigned down_mask);

/* Down-mask from a decoded key set (NKRO full set or boot slots). */
unsigned kbm_v43_down_mask(const uint8_t *keys, int count);

/* Build the LED output report payload (without report-ID byte;
 * the caller prepends it when report_id != 0, per HID SET_REPORT
 * data stage rules). Descriptor path: map must carry LED output
 * fields; every recorded field is written from the lock state
 * (Compose/Kana always 0), padding stays 0, length = the output
 * report size proven by the descriptor. Returns payload length,
 * or 0 when the map proves no LED output (never invented). */
int kbm_v43_build_led_report(const KbmHidReportMap *map,
                             const KbmV43LockState *st,
                             uint8_t *out, size_t cap,
                             uint8_t *report_id);

/* Boot-protocol LED byte: bit0 Num, bit1 Caps, bit2 Scroll. */
uint8_t kbm_v43_boot_led_byte(const KbmV43LockState *st);

/* HID SET_REPORT: bRequest 0x09, wValue = (report_type<<8)|id,
 * report_type 2 = Output. Returns wValue; *b_request = 0x09. */
uint16_t kbm_v43_set_report_wvalue(uint8_t report_id, uint8_t *b_request);
