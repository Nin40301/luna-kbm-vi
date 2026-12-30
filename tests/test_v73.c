/* LUNA KBM VI v73 host tests: anti-judder preference remembered
 * across boots (state machine + config round-trip). */
#include "../src/kbm_v73.h"
#include "../src/kbm_config.h"
#include <stdio.h>
#include <string.h>

static int checks, fails;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main(void) {
    KbmV73State s;
    KbmV73Diag d;

    /* default: saved off restores off, raw 1:1 like v72 */
    kbm_v73_init(&s, 0);
    CHECK(s.saved == 0 && s.live == 0 && s.restored == 1);
    CHECK(s.restored_on == 0 && s.save_pending == 0);
    kbm_v73_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "off_saved"));
    CHECK(d.collected == 1 && d.live == 0 && d.saved == 0);

    /* saved on restores on at boot, named as restored */
    kbm_v73_init(&s, 1);
    CHECK(s.saved == 1 && s.live == 1 && s.restored_on == 1);
    kbm_v73_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "on_restored"));

    /* any nonzero saved value normalises to 1 */
    kbm_v73_init(&s, 7);
    CHECK(s.saved == 1 && s.live == 1);

    /* toggle on owes a save until recorded ok */
    kbm_v73_init(&s, 0);
    CHECK(kbm_v73_set_live(&s, 1) == 1);
    CHECK(s.live == 1 && s.saved == 0 && s.save_pending == 1);
    CHECK(s.toggles == 1 && s.restored == 0);
    kbm_v73_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "save_pending"));
    /* same value again: no toggle, still pending */
    CHECK(kbm_v73_set_live(&s, 1) == 0);
    CHECK(s.toggles == 1 && s.save_pending == 1);
    kbm_v73_record_save(&s, 1);
    CHECK(s.saved == 1 && s.save_pending == 0 && s.saves_ok == 1);
    kbm_v73_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "on_saved"));

    /* failed save never claims saved; retry ok closes it */
    CHECK(kbm_v73_set_live(&s, 0) == 1);
    kbm_v73_record_save(&s, 0);
    CHECK(s.live == 0 && s.saved == 1 && s.save_pending == 1);
    CHECK(s.saves_failed == 1);
    kbm_v73_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "save_pending"));
    kbm_v73_record_save(&s, 1);
    CHECK(s.saved == 0 && s.save_pending == 0 && s.saves_ok == 2);
    kbm_v73_diag(&s, 1, &d);
    CHECK(!strcmp(d.verdict, "off_saved"));

    /* toggling back to the saved value clears the debt */
    kbm_v73_init(&s, 0);
    kbm_v73_set_live(&s, 1);
    CHECK(s.save_pending == 1);
    kbm_v73_set_live(&s, 0);
    CHECK(s.save_pending == 0 && s.toggles == 2);

    /* not_collected is honest, nothing invented */
    kbm_v73_diag(NULL, 0, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));
    CHECK(d.collected == 0 && d.live == 0 && d.saved == 0);
    kbm_v73_diag(&s, 0, &d);
    CHECK(!strcmp(d.verdict, "not_collected"));

    /* config round-trip: default off, on survives write+parse,
     * old config without the key stays off */
    static KbmConfig c, c2;
    static char buf[131072];
    kbm_config_defaults(&c);
    CHECK(c.anti_judder == 0);
    c.anti_judder = 1;
    int n = kbm_config_write(&c, buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(strstr(buf, "anti_judder=1\n") != NULL);
    kbm_config_defaults(&c2);
    kbm_config_parse(&c2, buf);
    CHECK(c2.anti_judder == 1);
    kbm_config_defaults(&c2);
    kbm_config_parse(&c2, "[global]\ninject_hz=250\n");
    CHECK(c2.anti_judder == 0);
    kbm_config_defaults(&c2);
    kbm_config_parse(&c2, "[global]\nanti_judder=5\n");
    CHECK(c2.anti_judder == 1);
    /* config JSON exposes it too */
    n = kbm_config_json(&c, NULL, buf, sizeof(buf));
    CHECK(n > 0 && strstr(buf, "\"anti_judder\":1") != NULL);

    printf("test_v73: %d checks, %d fails\n", checks, fails);
    return fails ? 1 : 0;
}
