/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "kbm_v30.h"
int kbm_v30_infer_speed(int max_packet){ return max_packet>64?KBM_USB_SPEED_HIGH:KBM_USB_SPEED_UNKNOWN; }
int kbm_v30_interval_us(int speed,int b){
  if(b<1||b>16) return 0;
  if(speed==KBM_USB_SPEED_LOW||speed==KBM_USB_SPEED_FULL) return b*1000;
  if(speed==KBM_USB_SPEED_HIGH) return 125<<(b-1);
  return 0;
}
int kbm_v30_nominal_hz(int speed,int b){ int us=kbm_v30_interval_us(speed,b); return us?1000000/us:0; }
const char *kbm_v30_speed_name(int s){
  return s==KBM_USB_SPEED_LOW?"low":s==KBM_USB_SPEED_FULL?"full":s==KBM_USB_SPEED_HIGH?"high":"unknown";
}
