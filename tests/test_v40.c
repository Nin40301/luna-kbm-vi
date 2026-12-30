/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_v40.h"
#include "../src/kbm_keys.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
static int checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)
#define MS(x) ((uint64_t)(x) * 1000000ull)
static void kb(KbmEngine *e, uint8_t mods, uint8_t k1) {
    uint8_t r[8] = {mods,0,k1,0,0,0,0,0};
    assert(kbm_keyboard(e, 0, r, 8));
}
int main(void) {
    static KbmConfig c; kbm_config_defaults(&c);
    KbmProfile *g = kbm_config_profile(&c, "gta6"); CHECK(g);
    size_t n=0; const KbmV24Action *acts=kbm_v24_actions(&n); CHECK(n==161);
    size_t planned=0,amb=0,nop=0,miss=0;
    for(size_t i=0;i<n;++i){KbmV40Entry e;CHECK(kbm_v40_classify(i,&e)==0);
        CHECK(e.action==&acts[i]);
        if(e.cls==KBM_V39_PLANNED){++planned;CHECK(e.reason==KBM_V39_R_NONE&&e.prompt_id[0]);}
        else if(e.cls==KBM_V39_AMBIGUOUS){++amb;CHECK(e.prompt_id[0]);}
        else if(e.cls==KBM_V39_NO_PROMPT){++nop;CHECK(!e.prompt_id[0]);}
        else {++miss;CHECK(!e.prompt_id[0]);}
        if(e.prompt_id[0]&&!strcmp(e.catalog,"v40")){
            const KbmV38PromptDef *d=kbm_v40_prompt_by_id(e.prompt_id);
            CHECK(d&&!strcmp(d->def.action,e.profile_action));
            CHECK((e.cls==KBM_V39_AMBIGUOUS)==!strcmp(d->ambiguity,"button"));
        }
        if(!strcmp(e.action->ps_prompt,"triangle"))
            CHECK(e.cls==KBM_V39_AMBIGUOUS&&e.reason==KBM_V39_R_NO_EXF_SIGNAL);
    }
    CHECK(planned==68&&amb==37&&nop==56&&miss==0);
    KbmV35Input in={1,0,-1,KBM_LAYER_FOOT,0};
    KbmV40Summary s=kbm_v40_summary(KBM_LAYOUT_US,g,&in);
    CHECK(s.total_actions==161&&s.classified==161&&s.missing==0);
    CHECK(s.planned==68&&s.ambiguous==37&&s.no_prompt==56);
    CHECK(s.ambiguous_button==27&&s.ambiguous_exf==10&&s.gaps_closed==15);
    CHECK(s.supplement_total==15&&s.supplement_planned==4&&s.supplement_ambiguous==11);
    CHECK(s.coverage_total==107&&s.coverage_planned==73&&s.catalog_unanchored==26);
    size_t n40=0;const KbmV38PromptDef *supp=kbm_v40_prompts(&n40);CHECK(n40==15);
    const int layouts[]={KBM_LAYOUT_US,KBM_LAYOUT_ABNT2,KBM_LAYOUT_AZERTY,KBM_LAYOUT_QWERTZ,KBM_LAYOUT_JIS,KBM_LAYOUT_ISO};
    for(size_t li=0;li<sizeof(layouts)/sizeof(layouts[0]);++li){
        KbmV40Summary ls=kbm_v40_summary(layouts[li],g,&in);
        CHECK(ls.classified==161&&ls.missing==0&&ls.supplement_planned==4&&ls.coverage_planned==73);
        for(size_t i=0;i<n40;++i){KbmV38Resolution r;CHECK(kbm_v40_resolve(layouts[li],g,&supp[i],&in,&r)==0);
            CHECK(r.res.resolved_key[0]&&r.plan.plan.label_fits&&!r.draw_allowed);
            if(!strcmp(supp[i].ambiguity,"button"))CHECK(!r.plan_allowed&&!strcmp(r.reason,"ambiguous_button"));
            else CHECK(r.plan_allowed&&!strcmp(r.reason,"ok"));}
    }
    KbmV35Input off={0,0,-1,KBM_LAYER_FOOT,0};
    KbmV40Summary so=kbm_v40_summary(KBM_LAYOUT_US,g,&off);
    CHECK(so.classified==161&&so.supplement_planned==0&&so.coverage_planned==0);
    KbmV38Resolution r;
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"circle_dodge",&in,&r)==0&&!strcmp(r.res.resolved_key,"LALT"));
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"hold_dpad_down_quick_navigation",&in,&r)==0&&!strcmp(r.res.resolved_key,"Z"));
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"tap_dpad_up_r1_waink_scan",&in,&r)==0&&!strcmp(r.res.resolved_key,"Y"));
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"hold_l2_r3_inspect",&in,&r)==0&&!strcmp(r.res.resolved_key,"MOUSE3"));
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"dpad_up_phone_nav",&in,&r)==0&&!r.plan_allowed);
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"l3_pedal_hard_bike",&in,&r)==0&&!r.plan_allowed);
    /* Engine: tap/hold macros behind dodge/quick-nav/scan/inspect. */
    KbmEngine e;kbm_init(&e);kbm_profile_to_mapping(g,&e.map);
    KbmFrame f;uint64_t t=MS(1000);
    kb(&e,0x04,0);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kb(&e,0,0);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_CIRCLE); /* Alt tap dodge */
    kbm_frame(&e,t+=MS(200),&f);CHECK(f.buttons==0);
    kb(&e,0,0x1d);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kb(&e,0,0);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_DOWN); /* Z tap objective */
    kbm_frame(&e,t+=MS(200),&f);CHECK(f.buttons==0);
    kb(&e,0,0x1d);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kbm_frame(&e,t+=MS(400),&f);CHECK(f.buttons==KBM_BTN_DOWN); /* Z hold quick nav */
    kb(&e,0,0);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kb(&e,0,0x1c);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kb(&e,0,0);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==(KBM_BTN_UP|KBM_BTN_R1)); /* Y tap scan */
    kbm_frame(&e,t+=MS(200),&f);CHECK(f.buttons==0);
    kb(&e,0,0x1c);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kbm_frame(&e,t+=MS(400),&f);CHECK(f.buttons==KBM_BTN_DOWN); /* Y hold suboptions */
    kb(&e,0,0);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    uint8_t m3[4]={4,0,0,0},m0[4]={0,0,0,0};
    kbm_mouse(&e,0,m3,4,t);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kbm_mouse(&e,0,m0,4,t);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_R3); /* Mouse3 tap throw */
    kbm_frame(&e,t+=MS(200),&f);CHECK(f.buttons==0);
    kbm_mouse(&e,0,m3,4,t);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    kbm_frame(&e,t+=MS(400),&f);CHECK(f.buttons==(KBM_BTN_L2|KBM_BTN_R3)); /* hold inspect */
    kbm_mouse(&e,0,m0,4,t);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==0);
    /* Menu/phone arrows + Backspace reject/back. */
    kb(&e,0,0x52);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_UP);
    kb(&e,0,0x51);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_DOWN);
    kb(&e,0,0x50);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_LEFT);
    kb(&e,0,0x4f);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_RIGHT);
    kb(&e,0,0x2a);kbm_frame(&e,t+=MS(10),&f);CHECK(f.buttons==KBM_BTN_CIRCLE);
    kb(&e,0,0);
    KbmV40Entry e40;CHECK(kbm_v40_classify(n,&e40)==-1&&e40.cls==KBM_V39_MISSING);
    CHECK(kbm_v40_resolve_id(KBM_LAYOUT_US,g,"nope",&in,&r)==-1);
    printf("test_v40: %d checks PASS (acoes 161/161, gaps=15 fechados, cobertura=%zu/%zu)\n",checks,s.coverage_planned,s.coverage_total);
    return 0;
}
