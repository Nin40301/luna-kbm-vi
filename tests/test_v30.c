/* SPDX-License-Identifier: GPL-3.0-or-later
 * v30: HID amplo (bInterval por velocidade, MOUSE6-8, hwheel, nomes
 * ABNT2/ISO/JIS/F13-F24) + marcadores TV-first nas paginas. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/kbm_v30.h"
#include "../src/kbm_keys.h"
#include "../src/kbm_engine.h"

static int fails, checks;
#define CHECK(c) do{++checks; if(!(c)){++fails; printf("FAIL %d: %s\n",__LINE__,#c);}}while(0)

static char *slurp(const char *path){
    FILE *f=fopen(path,"rb"); if(!f) return NULL;
    fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET);
    char *b=malloc((size_t)n+1); if(!b){fclose(f);return NULL;}
    if(fread(b,1,(size_t)n,f)!=(size_t)n){free(b);fclose(f);return NULL;}
    b[n]=0; fclose(f); return b;
}

int main(void){
    /* bInterval: LS/FS linear ms, HS log microframes, unknown = 0 */
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_FULL,1)==1000);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_FULL,8)==8000);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_LOW,10)==10000);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,1)==125);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,2)==250);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,3)==500);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,4)==1000);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,7)==8000);
    CHECK(kbm_v30_nominal_hz(KBM_USB_SPEED_HIGH,1)==8000);
    CHECK(kbm_v30_nominal_hz(KBM_USB_SPEED_HIGH,4)==1000);
    CHECK(kbm_v30_nominal_hz(KBM_USB_SPEED_FULL,8)==125);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_UNKNOWN,1)==0);
    CHECK(kbm_v30_nominal_hz(KBM_USB_SPEED_UNKNOWN,1)==0);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,0)==0);
    CHECK(kbm_v30_interval_us(KBM_USB_SPEED_HIGH,17)==0);
    CHECK(kbm_v30_infer_speed(64)==KBM_USB_SPEED_UNKNOWN);
    CHECK(kbm_v30_infer_speed(128)==KBM_USB_SPEED_HIGH);
    CHECK(kbm_v30_infer_speed(1024)==KBM_USB_SPEED_HIGH);
    CHECK(!strcmp(kbm_v30_speed_name(KBM_USB_SPEED_HIGH),"high"));
    CHECK(!strcmp(kbm_v30_speed_name(99),"unknown"));

    /* nomes bindaveis novos (ABNT2/ISO/JIS/F13-F24/mute/vol) */
    CHECK(kbm_key_from_name("NONUS_HASH")==0x32);
    CHECK(kbm_key_from_name("KP_COMMA")==0x85);
    CHECK(kbm_key_from_name("INTL_RO")==0x87);
    CHECK(kbm_key_from_name("INTL_YEN")==0x89);
    CHECK(kbm_key_from_name("LANG1")==0x90);
    CHECK(kbm_key_from_name("lang2")==0x91);
    CHECK(kbm_key_from_name("F13")==0x68);
    CHECK(kbm_key_from_name("F24")==0x73);
    CHECK(kbm_key_from_name("MUTE")==0x7f);
    CHECK(kbm_key_from_name("VOL_UP")==0x80);
    CHECK(kbm_key_from_name("MOUSE6")==KBM_KEY_MOUSE6);
    CHECK(kbm_key_from_name("MOUSE8")==KBM_KEY_MOUSE8);
    CHECK(kbm_key_from_name("WHEEL_LEFT")==KBM_KEY_WHEEL_LEFT);
    CHECK(kbm_key_from_name("WHEEL_RIGHT")==KBM_KEY_WHEEL_RIGHT);
    CHECK(kbm_key_name(KBM_KEY_MOUSE7)&&!strcmp(kbm_key_name(KBM_KEY_MOUSE7),"MOUSE7"));

    /* engine: MOUSE6-8 chegam (buttons & 0xFF), nao sao descartados */
    KbmEngine e; kbm_init(&e);
    e.map.out[KBM_KEY_MOUSE6]=KBM_BTN_TRIANGLE;
    e.map.out[KBM_KEY_MOUSE8]=KBM_BTN_SQUARE;
    e.map.out[KBM_KEY_WHEEL_LEFT]=KBM_BTN_LEFT;
    e.map.out[KBM_KEY_WHEEL_RIGHT]=KBM_BTN_RIGHT;
    uint64_t t=1000000000ull;
    CHECK(kbm_mouse_i32(&e,1,(uint8_t)(1u<<5),0,0,0,t)==1);
    CHECK(e.down[KBM_KEY_MOUSE6]==1);
    KbmFrame f; kbm_frame(&e,t+1000000,&f);
    CHECK((f.buttons&KBM_BTN_TRIANGLE)!=0);
    CHECK(kbm_mouse_i32(&e,1,(uint8_t)(1u<<7),0,0,0,t+2000000)==1);
    CHECK(e.down[KBM_KEY_MOUSE6]==0 && e.down[KBM_KEY_MOUSE8]==1);
    kbm_frame(&e,t+3000000,&f);
    CHECK((f.buttons&KBM_BTN_SQUARE)!=0);
    /* hwheel vira pulso bindavel e expira */
    kbm_mouse_hwheel(&e,1,1,t+4000000);
    kbm_frame(&e,t+5000000,&f);
    CHECK((f.buttons&KBM_BTN_RIGHT)!=0);
    kbm_mouse_hwheel(&e,1,-1,t+6000000);
    kbm_frame(&e,t+7000000,&f);
    CHECK((f.buttons&KBM_BTN_LEFT)!=0 && (f.buttons&KBM_BTN_RIGHT)==0);
    kbm_frame(&e,t+900000000ull,&f);
    CHECK((f.buttons&(KBM_BTN_LEFT|KBM_BTN_RIGHT))==0);
    /* captura reconhece hwheel e MOUSE6 */
    e.capture_armed=1; e.captured=-1;
    kbm_mouse_hwheel(&e,1,1,t+10000000);
    CHECK(e.captured==KBM_KEY_WHEEL_RIGHT);
    /* disconnect solta MOUSE6-8 */
    kbm_mouse_i32(&e,1,(uint8_t)(1u<<6),0,0,0,t+11000000);
    CHECK(e.down[KBM_KEY_MOUSE7]==1);
    kbm_disconnect(&e,1);
    CHECK(e.down[KBM_KEY_MOUSE7]==0);

    /* TV-first nas paginas */
    const char *pages[]={"../web/test.html","../web/index.html","../web/hud.html"};
    for(int i=0;i<3;++i){
        char *h=slurp(pages[i]); CHECK(h!=NULL); if(!h) continue;
        CHECK(strstr(h,"v30 TV-first")!=NULL);
        CHECK(strstr(h,"5vh 5vw")!=NULL);
        CHECK(strstr(h,":focus-visible")!=NULL);
        CHECK(strstr(h,"prefers-reduced-motion")!=NULL);
        if(i<2) CHECK(strstr(h,"luna_font_scale")!=NULL);
        free(h);
    }
    printf("%s test_v30: %d checks, %d failures\n",fails?"FAIL":"PASS",checks,fails);
    return fails?1:0;
}
