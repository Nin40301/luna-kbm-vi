/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../src/kbm_prompt_icons.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do{ if(!(c)){ printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c); fails++; } }while(0)
static KbmPromptEvidence full(void){
    KbmPromptEvidence e; memset(&e,0,sizeof e);
    strcpy(e.title_id,"PPSA38500"); strcpy(e.game_version,"01.002.001");
    e.firmware=0x1423; e.shellui_overlay_ok=1; e.toast_icon_ok=1;
    e.prompt_signal_ok=1; e.signature_unique=1; e.backup_verified=1;
    e.user_approved=1; e.kill_switch_ready=1; return e;
}
int main(void){
    KbmPromptEvidence e=full();
    /* order: triangle->F first, then E/Space/R/Tab/Dpad */
    CHECK(!strcmp(kbm_prompt_stage_pc(KBM_PROMPT_STAGE_TRIANGLE_F),"F"));
    CHECK(!strcmp(kbm_prompt_stage_pc(KBM_PROMPT_STAGE_E),"E"));
    CHECK(!strcmp(kbm_prompt_stage_pc(KBM_PROMPT_STAGE_SPACE),"ESPACO"));
    CHECK(!strcmp(kbm_prompt_stage_pc(KBM_PROMPT_STAGE_R),"R"));
    CHECK(!strcmp(kbm_prompt_stage_pc(KBM_PROMPT_STAGE_TAB),"TAB"));
    CHECK(!strcmp(kbm_prompt_stage_pc(KBM_PROMPT_STAGE_DPAD),"SETAS"));
    /* full evidence: native + overlay allowed, card visible only in context */
    CHECK(kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_TRIANGLE_F,&e).allowed);
    CHECK(kbm_prompt_icons_decide(KBM_PROMPT_MODE_OVERLAY,KBM_PROMPT_STAGE_E,&e).allowed);
    CHECK(kbm_prompt_icons_card(KBM_PROMPT_MODE_OVERLAY,KBM_PROMPT_STAGE_TRIANGLE_F,&e,1).visible);
    CHECK(!kbm_prompt_icons_card(KBM_PROMPT_MODE_OVERLAY,KBM_PROMPT_STAGE_TRIANGLE_F,&e,0).visible);
    CHECK(kbm_prompt_icons_missing_mask(&e)==0);
    /* unknown version/title: collect only, never native */
    KbmPromptEvidence u=full(); u.game_version[0]=0;
    KbmPromptDecision d=kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_TRIANGLE_F,&u);
    CHECK(!d.allowed && d.collect_only && !strcmp(d.reason,"version_mismatch"));
    CHECK(kbm_prompt_icons_missing_mask(&u)&KBM_PROMPT_NEED_VERSION);
    u=full(); strcpy(u.title_id,"PPSA01547");
    CHECK(!kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_TRIANGLE_F,&u).allowed);
    /* no signal/signature/backup/approval/kill: fail closed */
    u=full(); u.prompt_signal_ok=-1;
    CHECK(!strcmp(kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_E,&u).reason,"no_prompt_signal"));
    u=full(); u.signature_unique=0;
    CHECK(!strcmp(kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_E,&u).reason,"signature_not_unique"));
    u=full(); u.backup_verified=0;
    CHECK(!strcmp(kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_E,&u).reason,"no_backup"));
    u=full(); u.user_approved=0;
    CHECK(!kbm_prompt_icons_decide(KBM_PROMPT_MODE_OVERLAY,KBM_PROMPT_STAGE_E,&u).allowed);
    u=full(); u.shellui_overlay_ok=-1;
    CHECK(!strcmp(kbm_prompt_icons_decide(KBM_PROMPT_MODE_OVERLAY,KBM_PROMPT_STAGE_E,&u).reason,"overlay_not_proven"));
    /* off/collect never act */
    CHECK(!kbm_prompt_icons_decide(KBM_PROMPT_MODE_OFF,KBM_PROMPT_STAGE_E,&e).allowed);
    CHECK(kbm_prompt_icons_decide(KBM_PROMPT_MODE_COLLECT,KBM_PROMPT_STAGE_E,&e).collect_only);
    /* v24 wiring: collect() fills only what the runtime really knows */
    KbmPromptEvidence c;
    kbm_prompt_icons_collect(&c,"PPSA38500",14,23,"active");
    CHECK(!strcmp(c.title_id,"PPSA38500"));
    CHECK(c.firmware==0x1423);
    CHECK(!strcmp(c.game_version,"01.002.001") && c.version_by_camera_match==1);
    CHECK(c.prompt_signal_ok==-1 && c.signature_unique==-1 &&
          c.shellui_overlay_ok==-1 && c.toast_icon_ok==-1 &&
          c.backup_verified==-1 && c.user_approved==-1 &&
          c.kill_switch_ready==-1);
    /* missing mask: title/version/firmware satisfied, the rest still missing */
    uint32_t m=kbm_prompt_icons_missing_mask(&c);
    CHECK(!(m&KBM_PROMPT_NEED_TITLE) && !(m&KBM_PROMPT_NEED_VERSION) &&
          !(m&KBM_PROMPT_NEED_FIRMWARE));
    CHECK((m&KBM_PROMPT_NEED_SIGNAL) && (m&KBM_PROMPT_NEED_SIGNATURE) &&
          (m&KBM_PROMPT_NEED_BACKUP) && (m&KBM_PROMPT_NEED_APPROVAL) &&
          (m&KBM_PROMPT_NEED_KILL));
    /* collect mode still never acts; native still blocked by missing items */
    CHECK(kbm_prompt_icons_decide(KBM_PROMPT_MODE_COLLECT,KBM_PROMPT_STAGE_TRIANGLE_F,&c).collect_only);
    CHECK(!kbm_prompt_icons_decide(KBM_PROMPT_MODE_NATIVE,KBM_PROMPT_STAGE_TRIANGLE_F,&c).allowed);
    /* every proving state counts; unsupported/waiting/off do not */
    const char *proving[]={"detect","blocked","attached","active"};
    for (int i=0;i<4;i++){ kbm_prompt_icons_collect(&c,"PPSA38500",14,23,proving[i]);
        CHECK(c.version_by_camera_match==1); }
    const char *notproving[]={"unsupported","waiting","off",""};
    for (int i=0;i<4;i++){ kbm_prompt_icons_collect(&c,"PPSA38500",14,23,notproving[i]);
        CHECK(c.game_version[0]==0 && c.version_by_camera_match==0); }
    /* other GTA edition: no version inference even if state says active */
    kbm_prompt_icons_collect(&c,"PPSA01547",14,23,"active");
    CHECK(c.game_version[0]==0 && c.version_by_camera_match==0);
    /* unknown firmware stays unknown, never invented */
    kbm_prompt_icons_collect(&c,"PPSA38500",0,0,"active");
    CHECK(c.firmware==0);
    kbm_prompt_icons_collect(&c,NULL,14,23,NULL);
    CHECK(c.title_id[0]==0 && c.game_version[0]==0 && c.firmware==0x1423);
    /* summary: values when collected, honest FALTA list, JSON-safe */
    char sum[512];
    kbm_prompt_icons_collect(&c,"PPSA38500",14,23,"active");
    CHECK(kbm_prompt_icons_summary_pt(&c,sum,sizeof sum)>0);
    CHECK(strstr(sum,"PPSA38500") && strstr(sum,"01.002.001") &&
          strstr(sum,"14.23") && strstr(sum,"FALTA") &&
          strstr(sum,"nao coletado") && !strchr(sum,'"') && !strchr(sum,'\\'));
    kbm_prompt_icons_collect(&c,"",0,0,"waiting");
    CHECK(kbm_prompt_icons_summary_pt(&c,sum,sizeof sum)>0);
    CHECK(strstr(sum,"nao coletada") && strstr(sum,"waiting"));
    printf("prompt_icons: %s\n", fails?"FAIL":"PASS");
    return fails?1:0;
}
