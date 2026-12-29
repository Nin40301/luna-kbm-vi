/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host tests for the pure prompt-render decision layer. Synthetic bytes
 * and hashes only: nothing here is a console signature or a proven
 * tuple from the game. */
#include "../src/kbm_prompt_render.h"
#include <stdio.h>
#include <string.h>
static int fails;
#define CHECK(c) do{ if(!(c)){ printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c); fails++; } }while(0)

/* ---- AOB ---- */
static void test_aob(void){
    /* site at offset 4: 48 8B 05 ?? ?? ?? ?? 48 85 C0 */
    const uint8_t buf[] = {0x90,0x90,0x90,0x90,
                           0x48,0x8B,0x05,0x11,0x22,0x33,0x44,0x48,0x85,0xC0,
                           0x90,0x90};
    const uint8_t pat_b[] = {0x48,0x8B,0x05,0,0,0,0,0x48,0x85,0xC0};
    const uint8_t pat_m[] = {0xFF,0xFF,0xFF,0,0,0,0,0xFF,0xFF,0xFF};
    KbmPrAobPattern pat = {pat_b, pat_m, sizeof pat_b};
    size_t off = 999;
    CHECK(kbm_prompt_render_aob_count(buf,sizeof buf,&pat,&off)==1 && off==4);
    /* unique + expected prologue (longer than pattern is allowed) */
    KbmPrAobResult r = kbm_prompt_render_aob_check(buf,sizeof buf,&pat,
                                                   buf+4,10);
    CHECK(r.ok && r.unique && r.expected_ok && r.count==1 && r.offset==4);
    CHECK(!strcmp(r.reason,"unique_expected_ok"));
    /* expected diverges -> refused even though AOB is unique */
    const uint8_t wrong[] = {0x48,0x8B,0x05,0x99};
    r = kbm_prompt_render_aob_check(buf,sizeof buf,&pat,wrong,sizeof wrong);
    CHECK(!r.ok && r.unique && !r.expected_ok &&
          !strcmp(r.reason,"expected_mismatch"));
    /* expected required: uniqueness alone never suffices */
    r = kbm_prompt_render_aob_check(buf,sizeof buf,&pat,NULL,0);
    CHECK(!r.ok && !strcmp(r.reason,"no_expected_bytes"));
    /* expected running past the buffer end refuses, never reads past */
    r = kbm_prompt_render_aob_check(buf,sizeof buf,&pat,buf,sizeof buf);
    CHECK(!r.ok && !strcmp(r.reason,"expected_out_of_range"));
    /* 0 matches */
    const uint8_t nb[] = {0xDE,0xAD}, nm[] = {0xFF,0xFF};
    KbmPrAobPattern np = {nb,nm,2};
    r = kbm_prompt_render_aob_check(buf,sizeof buf,&np,nb,2);
    CHECK(!r.ok && r.count==0 && !strcmp(r.reason,"no_match"));
    /* 2 matches (incl. overlapping): not unique, first offset reported */
    const uint8_t dup[] = {0xAA,0xAA,0xAA};
    const uint8_t db[] = {0xAA,0xAA}, dm[] = {0xFF,0xFF};
    KbmPrAobPattern dp = {db,dm,2};
    CHECK(kbm_prompt_render_aob_count(dup,sizeof dup,&dp,&off)==2 && off==0);
    r = kbm_prompt_render_aob_check(dup,sizeof dup,&dp,db,2);
    CHECK(!r.ok && !r.unique && r.count==2 && !strcmp(r.reason,"not_unique"));
    /* partial mask bits constrain only the masked nibble */
    const uint8_t pb[] = {0x40}, pm[] = {0xF0};
    KbmPrAobPattern pp = {pb,pm,1};
    const uint8_t pbuf[] = {0x41,0x4F,0x51};
    CHECK(kbm_prompt_render_aob_count(pbuf,sizeof pbuf,&pp,NULL)==2);
    /* degenerate patterns refuse instead of matching everywhere */
    const uint8_t wm[] = {0,0};
    KbmPrAobPattern wp = {db,wm,2};
    CHECK(kbm_prompt_render_aob_count(buf,sizeof buf,&wp,NULL)==0);
    r = kbm_prompt_render_aob_check(buf,sizeof buf,&wp,db,2);
    CHECK(!r.ok && !strcmp(r.reason,"invalid_pattern"));
    KbmPrAobPattern ep = {db,dm,0};
    CHECK(kbm_prompt_render_aob_count(buf,sizeof buf,&ep,NULL)==0);
    CHECK(kbm_prompt_render_aob_count(NULL,sizeof buf,&pat,NULL)==0);
    CHECK(kbm_prompt_render_aob_count(buf,3,&pat,NULL)==0); /* pat > buf */
    /* match flush against the end of the buffer */
    CHECK(kbm_prompt_render_aob_count(buf+4,10,&pat,&off)==1 && off==0);
}

/* ---- E x F signal machine ---- */
static KbmPrEvent ev_e(void){ /* synthetic interact event on foot */
    KbmPrEvent e; memset(&e,0,sizeof e);
    e.at_ms=1000; e.frame_id=50; e.site_id=7; e.icon_id=3;
    e.action_hash=0xE001; e.label_hash=0x1ABE1; e.caller_id=11;
    e.in_vehicle=0; e.in_menu=0; e.hold_variant=0;
    return e;
}
static KbmPrTuple tuple_e(void){
    KbmPrTuple t; memset(&t,0,sizeof t);
    t.site_id=7; t.icon_id=3; t.action_hash=0xE001; t.label_hash=0x1ABE1;
    t.caller_id=11; t.in_vehicle=0; t.in_menu=0; t.hold_variant=0;
    t.show=KBM_PR_SHOW_E; return t;
}
static KbmPrTuple tuple_f(void){ /* vehicle enter, on foot */
    KbmPrTuple t=tuple_e();
    t.action_hash=0xF001; t.label_hash=0x1ABF1; t.caller_id=12;
    t.show=KBM_PR_SHOW_F; return t;
}
static void test_signal(void){
    KbmPrTuple table[2] = {tuple_e(), tuple_f()};
    KbmPrGate gate = {1, KBM_PR_OWNER_KBM};
    KbmPrEvent e = ev_e();
    /* exact tuple E -> SHOW_E, F blocked, E free */
    KbmPrDecision d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_E && d.state==KBM_PR_STATE_PROVEN_E);
    CHECK(d.block_f && !d.block_e && !strcmp(d.reason,"proven_e"));
    /* exact tuple F -> SHOW_F, E blocked */
    e.action_hash=0xF001; e.label_hash=0x1ABF1; e.caller_id=12;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_F && d.block_e && !d.block_f);
    /* freshness boundary: 120 ms ok, 121 stale, future stale, frame moved */
    e = ev_e();
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1120,50).show==KBM_PR_SHOW_E);
    d = kbm_prompt_render_decide(&e,table,2,&gate,1121,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && d.state==KBM_PR_STATE_STALE);
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,999,50).show==KBM_PR_SHOW_KEEP);
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,51);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"stale_frame"));
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1000,0).show==KBM_PR_SHOW_E);
    /* toggle OFF / wrong owner kill perfect evidence immediately */
    KbmPrGate g2 = {0, KBM_PR_OWNER_KBM};
    d = kbm_prompt_render_decide(&e,table,2,&g2,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"toggle_off"));
    g2.toggle_on=1; g2.owner=KBM_PR_OWNER_DUALSENSE;
    d = kbm_prompt_render_decide(&e,table,2,&g2,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"owner_not_kbm"));
    g2.owner=KBM_PR_OWNER_SYSTEM;
    CHECK(kbm_prompt_render_decide(&e,table,2,&g2,1000,50).show==KBM_PR_SHOW_KEEP);
    g2.owner=KBM_PR_OWNER_UNKNOWN;
    CHECK(kbm_prompt_render_decide(&e,table,2,&g2,1000,50).show==KBM_PR_SHOW_KEEP);
    /* context vetoes */
    e = ev_e(); e.in_menu=1;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"in_menu"));
    e = ev_e(); e.in_menu=-1;
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    e = ev_e(); e.in_vehicle=-1;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"context_unknown"));
    /* incoherent context: E-on-foot tuple while in vehicle never matches */
    e = ev_e(); e.in_vehicle=1;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"unknown_tuple"));
    /* hold: tuple demands tap, hold/unknown variant keep */
    e = ev_e(); e.hold_variant=1;
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    e = ev_e(); e.hold_variant=-1;
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    /* tuple proven hold-insensitive (-1) accepts any variant */
    KbmPrTuple any_hold[1] = {tuple_e()}; any_hold[0].hold_variant=-1;
    CHECK(kbm_prompt_render_decide(&e,any_hold,1,&gate,1000,50).show==KBM_PR_SHOW_E);
    e.hold_variant=1;
    CHECK(kbm_prompt_render_decide(&e,any_hold,1,&gate,1000,50).show==KBM_PR_SHOW_E);
    /* partial/unknown tuple: any single field off -> KEEP */
    e = ev_e(); e.label_hash=0x9999;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && d.state==KBM_PR_STATE_UNKNOWN);
    e = ev_e(); e.site_id=8;
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    e = ev_e(); e.icon_id=4;
    CHECK(kbm_prompt_render_decide(&e,table,2,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    /* no site / no signal fields at all */
    e = ev_e(); e.site_id=0;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"no_site"));
    e = ev_e(); e.action_hash=e.label_hash=0; e.caller_id=0;
    d = kbm_prompt_render_decide(&e,table,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"no_signal"));
    /* empty/absent table (the shipped state: no proven tuples yet) */
    e = ev_e();
    d = kbm_prompt_render_decide(&e,NULL,0,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && !strcmp(d.reason,"no_tuples"));
    /* same exact tuple proven E and F -> ambiguous forever */
    KbmPrTuple conflict[2] = {tuple_e(), tuple_e()};
    conflict[1].show=KBM_PR_SHOW_F;
    d = kbm_prompt_render_decide(&e,conflict,2,&gate,1000,50);
    CHECK(d.show==KBM_PR_SHOW_KEEP && d.state==KBM_PR_STATE_AMBIGUOUS);
    /* duplicate identical rows are fine */
    KbmPrTuple dup[2] = {tuple_e(), tuple_e()};
    CHECK(kbm_prompt_render_decide(&e,dup,2,&gate,1000,50).show==KBM_PR_SHOW_E);
    /* invalid rows never match: context-only, menu, KEEP show, vague ctx */
    KbmPrTuple bad[1] = {tuple_e()};
    bad[0].action_hash=bad[0].label_hash=0; bad[0].caller_id=0;
    e.action_hash=e.label_hash=0; e.caller_id=0;
    CHECK(kbm_prompt_render_decide(&e,bad,1,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    e = ev_e(); bad[0]=tuple_e(); bad[0].in_menu=1; e.in_menu=0;
    CHECK(kbm_prompt_render_decide(&e,bad,1,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    bad[0]=tuple_e(); bad[0].show=KBM_PR_SHOW_KEEP;
    CHECK(kbm_prompt_render_decide(&e,bad,1,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    bad[0]=tuple_e(); bad[0].in_vehicle=-1;
    CHECK(kbm_prompt_render_decide(&e,bad,1,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    /* NULL event/gate refuse */
    CHECK(kbm_prompt_render_decide(NULL,table,2,&gate,1000,50).show==KBM_PR_SHOW_KEEP);
    CHECK(kbm_prompt_render_decide(&e,table,2,NULL,1000,50).show==KBM_PR_SHOW_KEEP);
    /* names */
    CHECK(!strcmp(kbm_prompt_render_show_name(KBM_PR_SHOW_KEEP),"show_keep"));
    CHECK(!strcmp(kbm_prompt_render_state_name(KBM_PR_STATE_AMBIGUOUS),"ambiguous"));
}

/* ---- restore journal ---- */
typedef struct { uint8_t mem[4][16]; int writes, reads, fail_write_id, corrupt_id; } Fake;
static int fake_write(void *ctx, uint64_t id, const uint8_t *b, size_t n){
    Fake *f=ctx; f->writes++;
    if ((int)id==f->fail_write_id) return 0;
    memcpy(f->mem[id],b,n); return 1;
}
static int fake_read(void *ctx, uint64_t id, uint8_t *b, size_t n){
    Fake *f=ctx; f->reads++;
    memcpy(b,f->mem[id],n);
    if ((int)id==f->corrupt_id) b[0]^=0xFF;
    return 1;
}
static void test_journal(void){
    const uint8_t orig1[]={0x48,0x8B,0x05,0x11}, orig2[]={0x90,0x90};
    KbmPrJournal j; Fake f; memset(&f,0,sizeof f);
    f.fail_write_id=-1; f.corrupt_id=-1;
    memset(f.mem,0xCC,sizeof f.mem); /* patched-over state */
    kbm_prompt_render_journal_init(&j);
    CHECK(j.phase==KBM_PR_JOURNAL_IDLE && j.journal[0]==-1);
    CHECK(kbm_prompt_render_journal_record(&j,1,orig1,4));
    CHECK(kbm_prompt_render_journal_record(&j,2,orig2,2));
    CHECK(kbm_prompt_render_journal_record(&j,1,orig1,4)); /* identical: ok */
    CHECK(j.count==2);
    const uint8_t other[]={0x48,0x8B,0x05,0x22};
    CHECK(!kbm_prompt_render_journal_record(&j,1,other,4)); /* conflict */
    CHECK(!kbm_prompt_render_journal_record(&j,3,orig1,0));
    CHECK(!kbm_prompt_render_journal_record(&j,3,orig1,17)); /* > MAX */
    /* order enforced: no restore/verify before drain succeeds */
    CHECK(kbm_prompt_render_journal_restore(&j,fake_write,&f)==KBM_PR_JOURNAL_IDLE);
    CHECK(kbm_prompt_render_journal_verify(&j,fake_read,&f)==KBM_PR_JOURNAL_IDLE);
    CHECK(f.writes==0 && f.reads==0);
    CHECK(kbm_prompt_render_journal_begin_drain(&j));
    CHECK(!kbm_prompt_render_journal_record(&j,3,orig1,4)); /* closed */
    /* drain failure: FAILED, journaled, retryable, nothing restored */
    CHECK(kbm_prompt_render_journal_drain_done(&j,0)==KBM_PR_JOURNAL_FAILED);
    CHECK(j.journal[0]==0 && f.writes==0);
    CHECK(kbm_prompt_render_journal_restore(&j,fake_write,&f)==KBM_PR_JOURNAL_FAILED);
    CHECK(kbm_prompt_render_journal_drain_done(&j,1)==KBM_PR_JOURNAL_RESTORE);
    CHECK(j.journal[0]==1);
    /* verify before restore refused */
    CHECK(kbm_prompt_render_journal_verify(&j,fake_read,&f)==KBM_PR_JOURNAL_RESTORE);
    /* partial restore failure: entry 1 done, entry 2 pending, retry
     * rewrites only the pending one */
    f.fail_write_id=2;
    CHECK(kbm_prompt_render_journal_restore(&j,fake_write,&f)==KBM_PR_JOURNAL_FAILED);
    CHECK(j.journal[1]==0 && j.entries[0].restored && !j.entries[1].restored);
    CHECK(!memcmp(f.mem[1],orig1,4));
    f.fail_write_id=-1; f.writes=0;
    CHECK(kbm_prompt_render_journal_restore(&j,fake_write,&f)==KBM_PR_JOURNAL_VERIFY);
    CHECK(f.writes==1 && j.journal[1]==1); /* only pending rewritten */
    /* verify mismatch: FAILED, never DONE; fixing memory lets retry pass */
    f.corrupt_id=2;
    CHECK(kbm_prompt_render_journal_verify(&j,fake_read,&f)==KBM_PR_JOURNAL_FAILED);
    CHECK(j.journal[2]==0 && !j.entries[1].verified);
    f.corrupt_id=-1;
    CHECK(kbm_prompt_render_journal_verify(&j,fake_read,&f)==KBM_PR_JOURNAL_DONE);
    CHECK(j.journal[0]==1 && j.journal[1]==1 && j.journal[2]==1);
    CHECK(!memcmp(f.mem[2],orig2,2));
    CHECK(!strcmp(kbm_prompt_render_journal_phase_name(j.phase),"done"));
    /* empty journal: drain/restore/verify still journaled, ends DONE */
    kbm_prompt_render_journal_init(&j);
    CHECK(kbm_prompt_render_journal_begin_drain(&j));
    CHECK(kbm_prompt_render_journal_drain_done(&j,1)==KBM_PR_JOURNAL_RESTORE);
    CHECK(kbm_prompt_render_journal_restore(&j,NULL,NULL)==KBM_PR_JOURNAL_VERIFY);
    CHECK(kbm_prompt_render_journal_verify(&j,NULL,NULL)==KBM_PR_JOURNAL_DONE);
    /* missing backend with entries fails instead of claiming rollback */
    kbm_prompt_render_journal_init(&j);
    CHECK(kbm_prompt_render_journal_record(&j,1,orig1,4));
    kbm_prompt_render_journal_begin_drain(&j);
    kbm_prompt_render_journal_drain_done(&j,1);
    CHECK(kbm_prompt_render_journal_restore(&j,NULL,NULL)==KBM_PR_JOURNAL_FAILED);
    CHECK(!strcmp(j.reason,"no_write_backend"));
    /* capacity: MAX entries fit, one more refuses */
    kbm_prompt_render_journal_init(&j);
    for (uint64_t i=0;i<KBM_PR_JOURNAL_MAX_ENTRIES;i++)
        CHECK(kbm_prompt_render_journal_record(&j,100+i,orig2,2));
    CHECK(!kbm_prompt_render_journal_record(&j,999,orig2,2));
    CHECK(!strcmp(j.reason,"journal_full"));
}

int main(void){
    test_aob();
    test_signal();
    test_journal();
    printf("prompt_render: %s\n", fails?"FAIL":"PASS");
    return fails?1:0;
}
