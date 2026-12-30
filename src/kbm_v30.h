/* SPDX-License-Identifier: GPL-3.0-or-later
 * v30 HID amplo: bInterval only means something with the negotiated
 * USB speed. LS/FS: linear milliseconds. HS: 125us * 2^(bInterval-1).
 * Unknown speed is declared unknown (0), never guessed as ms. */
#pragma once
#include <stdint.h>
enum { KBM_USB_SPEED_UNKNOWN=0, KBM_USB_SPEED_LOW=1, KBM_USB_SPEED_FULL=2, KBM_USB_SPEED_HIGH=3 };
/* Only hard inference: interrupt wMaxPacketSize > 64 exists only on HS.
 * Anything else stays UNKNOWN until the OS speed is read for real. */
int kbm_v30_infer_speed(int max_packet);
int kbm_v30_interval_us(int speed, int b_interval);   /* 0 = unknown/invalid */
int kbm_v30_nominal_hz(int speed, int b_interval);    /* 0 = unknown/invalid */
const char *kbm_v30_speed_name(int speed);
