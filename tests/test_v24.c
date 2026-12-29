/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v24.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(x) do{ if(!(x)){ printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#x); fails++; } }while(0)
int main(void){
    size_t n=0; const KbmV24Action *a=kbm_v24_actions(&n);
    CHECK(a && n>=90);
    /* Every context has at least one action; no missing layer. */
    for(int c=0;c<KBM_V24_CTX_COUNT;c++){ int found=0;
        for(size_t i=0;i<n;i++) if(a[i].context==(KbmV24Context)c) found=1;
        CHECK(found); }
    /* E/F separated; triangle is ambiguous without action signal. */
    CHECK(!kbm_v24_resolve_prompt(KBM_V24_CTX_FOOT,"triangle",NULL));
    const KbmV24Action *f=kbm_v24_resolve_prompt(KBM_V24_CTX_FOOT,"triangle","vehicle_enter_exit");
    const KbmV24Action *e=kbm_v24_resolve_prompt(KBM_V24_CTX_FOOT,"triangle","interact");
    CHECK(f && !strcmp(f->pc_key,"F"));
    CHECK(e && !strcmp(e->pc_key,"E"));
    CHECK(!kbm_v24_resolve_prompt(KBM_V24_CTX_FOOT,"square",NULL)); /* R vs V */
    CHECK(kbm_v24_resolve_prompt(KBM_V24_CTX_FOOT,"square","reload"));
    CHECK(kbm_v24_resolve_prompt(KBM_V24_CTX_MAP,"dpad_right","map_index"));
    /* WASD never fires on foot; W accelerates only in car. */
    CHECK(!strcmp(kbm_v24_find_action(KBM_V24_CTX_FOOT,"move_forward")->pc_key,"W"));
    CHECK(!strcmp(kbm_v24_find_action(KBM_V24_CTX_CAR,"accelerate")->fallback_pad,"r2_ramp"));
    CHECK(!kbm_v24_find_action(KBM_V24_CTX_PASSENGER,"accelerate"));
    /* One owner + release/discard on transitions, PS menu return. */
    KbmV24Arbiter ar; kbm_v24_arbiter_init(&ar);
    CHECK(kbm_v24_arbitrate(&ar,1000,1,0,0,0,KBM_V24_CTX_FOOT,300)==KBM_V24_OWNER_KBM);
    CHECK(kbm_v24_arbitrate(&ar,1100,0,0,1,0,KBM_V24_CTX_FOOT,300)==KBM_V24_OWNER_PS_MENU);
    CHECK(ar.release_all && ar.discard_mouse);
    CHECK(kbm_v24_arbitrate(&ar,1200,1,0,0,0,KBM_V24_CTX_FOOT,300)==KBM_V24_OWNER_KBM);
    CHECK(ar.context==KBM_V24_CTX_FOOT);
    CHECK(kbm_v24_arbitrate(&ar,1300,0,1,0,0,KBM_V24_CTX_FOOT,300)==KBM_V24_OWNER_DUALSENSE);
    CHECK(kbm_v24_arbitrate(&ar,1400,1,0,0,0,KBM_V24_CTX_FOOT,300)==KBM_V24_OWNER_DUALSENSE);
    CHECK(kbm_v24_arbitrate(&ar,1700,1,0,0,0,KBM_V24_CTX_FOOT,300)==KBM_V24_OWNER_KBM);
    /* Raw mouse: diagonal angle, micro, flick, no deadzone/accel. */
    KbmV24RawMouse m; kbm_v24_raw_init(&m); int64_t dx,dy;
    kbm_v24_raw_add(&m,2,1); kbm_v24_raw_add(&m,1,0);
    kbm_v24_raw_drain(&m,1000,100,100,&dx,&dy);
    CHECK(dx==3000 && dy==1000);
    kbm_v24_raw_add_milli(&m,1,-1);
    kbm_v24_raw_drain(&m,1000,100,100,&dx,&dy);
    CHECK(dx==1 && dy==-1); /* micro movement is not eaten */
    kbm_v24_raw_add(&m,300,200);
    kbm_v24_raw_drain(&m,1000,100,100,&dx,&dy);
    CHECK(dx==300000 && dy==200000); /* flick not axis-clamped */
    kbm_v24_raw_add(&m,10,10); kbm_v24_raw_discard(&m);
    kbm_v24_raw_drain(&m,1000,100,100,&dx,&dy);
    CHECK(dx==0 && dy==0 && m.discarded==1);
    /* Gate fail-closed until every proof exists. */
    KbmV24Gate g={"PPSA38500","01.002.001",0x1423,-1,-1,-1,-1,-1,1};
    CHECK(!kbm_v24_gate_decide(&g).inject_allowed);
    CHECK(kbm_v24_gate_decide(&g).collect_only);
    g.signature_unique=1; g.prompt_signal_ok=1; g.backup_verified=1;
    g.user_approved=1; g.kill_switch_ready=1;
    CHECK(kbm_v24_gate_decide(&g).inject_allowed);
    g.title_id="PPSA01547";
    CHECK(!kbm_v24_gate_decide(&g).inject_allowed);
    KbmV24RawHistory h; kbm_v24_raw_history_init(&h);
    CHECK(kbm_v24_raw_history_feed(&h,1000,"ativa","foot",10,20,1000,1000,1,1));
    CHECK(!kbm_v24_raw_history_feed(&h,1100,"ativa","foot",10,20,1000,1000,1,1));
    CHECK(kbm_v24_raw_history_feed(&h,2000,"hook_stale","foot",2000,20,250,250,1,0));
    CHECK(h.count==2 && kbm_v24_raw_history_get(&h,1)->zoom_x_milli==250);
    if(fails){ printf("test_v24: %d failures\n",fails); return 1; }
    printf("test_v24: PASS (%zu actions)\n",n);
    return 0;
}
/* history checks appended via main wrapper below */
