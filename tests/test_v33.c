/* v33 context/layer arbiter tests. */
#include "../src/kbm_v33.h"
#include "../src/kbm_engine.h"
#include <stdio.h>
#include <string.h>
static int checks, fails;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
static KbmV33Input in(uint64_t t, int veh, int menu) {
    KbmV33Input i; memset(&i, 0, sizeof(i));
    i.now_ms = t; i.detection_live = 1; i.in_vehicle = veh; i.in_menu = menu;
    i.vehicle_class = 0x1111; i.learned_layer = -1;
    i.layers_mask = KBM_LAYER_BIT(KBM_LAYER_VEHICLE) | KBM_LAYER_BIT(KBM_LAYER_MOTO) |
                    KBM_LAYER_BIT(KBM_LAYER_BOAT) | KBM_LAYER_BIT(KBM_LAYER_SWIM) |
                    KBM_LAYER_BIT(KBM_LAYER_MAP) | KBM_LAYER_BIT(KBM_LAYER_PASSENGER);
    return i;
}
int main(void) {
    KbmV33 s; KbmV33Input i; KbmV33Decision d;
    /* foot -> vehicle needs 300 ms stable; flicker never flips */
    kbm_v33_init(&s);
    i = in(0, 0, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT && d.context == KBM_V33_CTX_FOOT);
    i = in(100, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT); /* stabilizing */
    i = in(200, 0, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT);
    i = in(300, 1, 0); d = kbm_v33_step(&s, &i);
    i = in(599, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT);
    i = in(600, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_VEHICLE && d.in_vehicle && d.auto_layer);
    CHECK(d.confidence >= 80 && d.source == KBM_V33_SRC_AUTO);
    /* B pin to moto survives unknown flicker + menu + stick */
    kbm_v33_manual_pin(&s, KBM_LAYER_MOTO);
    i = in(700, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_MOTO && d.source == KBM_V33_SRC_MANUAL);
    i = in(800, -1, -1); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_MOTO && d.pin_active);
    i = in(5000, -1, -1); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_MOTO); /* pin holds without detection */
    i = in(5100, 1, 1); d = kbm_v33_step(&s, &i);
    CHECK(d.menu_mode && d.want_layer == KBM_LAYER_FOOT && d.pin_active);
    /* menu exit flicker: stabilizing, then restore pin layer */
    i = in(5200, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.menu_mode && !strcmp(d.reason, "menu_exit_stabilizing"));
    i = in(5250, 1, 1); d = kbm_v33_step(&s, &i);
    CHECK(d.menu_mode);
    i = in(5300, 1, 0); d = kbm_v33_step(&s, &i);
    i = in(5500, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(!d.menu_mode && d.want_layer == KBM_LAYER_MOTO);
    /* stick forced foot, pin preserved */
    i = in(5600, 1, 0); i.stick_mode = 1; d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT && d.pin_active);
    i = in(5700, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_MOTO);
    /* proven exit: immediate foot, vehicle pin expires */
    i = in(5800, 0, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT && !d.pin_active && s.pins_expired >= 1);
    /* unknown grace: vehicle held 750 ms, then doubt=foot */
    i = in(6000, 1, 0); d = kbm_v33_step(&s, &i);
    i = in(6300, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_VEHICLE);
    i = in(6400, -1, -1); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_VEHICLE && d.source == KBM_V33_SRC_GRACE);
    i = in(7100, -1, -1); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_VEHICLE);
    i = in(7200, -1, -1); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_FOOT && d.source == KBM_V33_SRC_DOUBT);
    /* learned boat; passenger never learned; class 0 keeps layer */
    kbm_v33_init(&s);
    i = in(0, 0, 0); kbm_v33_step(&s, &i);
    i = in(100, 1, 0); i.learned_layer = KBM_LAYER_BOAT; kbm_v33_step(&s, &i);
    i = in(400, 1, 0); i.learned_layer = KBM_LAYER_BOAT; d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_BOAT);
    i = in(500, 1, 0); i.vehicle_class = 0; i.learned_layer = KBM_LAYER_MOTO;
    d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_BOAT); /* class 0 = read fail, keep */
    /* stable new class reloads learned; flicker class does not */
    i = in(600, 1, 0); i.vehicle_class = 0x2222; i.learned_layer = KBM_LAYER_MOTO;
    d = kbm_v33_step(&s, &i); CHECK(d.want_layer == KBM_LAYER_BOAT);
    i = in(700, 1, 0); i.vehicle_class = 0x3333; i.learned_layer = KBM_LAYER_MOTO;
    d = kbm_v33_step(&s, &i); CHECK(d.want_layer == KBM_LAYER_BOAT);
    i = in(1000, 1, 0); i.vehicle_class = 0x3333; i.learned_layer = KBM_LAYER_MOTO;
    d = kbm_v33_step(&s, &i); CHECK(d.want_layer == KBM_LAYER_MOTO);
    /* foot pin (swim) expires on proven vehicle entry, not before */
    kbm_v33_init(&s);
    i = in(0, 0, 0); kbm_v33_step(&s, &i);
    kbm_v33_manual_pin(&s, KBM_LAYER_SWIM);
    i = in(100, 0, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_SWIM && d.manual_active);
    i = in(200, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_SWIM); /* pin holds until entry proven */
    i = in(500, 1, 0); d = kbm_v33_step(&s, &i);
    CHECK(d.want_layer == KBM_LAYER_VEHICLE && !d.pin_active);
    /* overlay forced, names */
    i = in(600, 1, 0); i.overlay = 1; d = kbm_v33_step(&s, &i);
    CHECK(d.context == KBM_V33_CTX_FORCED && d.want_layer == KBM_LAYER_FOOT);
    CHECK(!strcmp(kbm_v33_context_name(KBM_V33_CTX_MENU), "menu"));
    CHECK(!strcmp(kbm_v33_source_name(KBM_V33_SRC_DOUBT), "doubt_foot"));
    CHECK(s.transitions >= 1);
    printf("%s test_v33 %d checks\n", fails ? "FAIL" : "PASS", checks);
    return fails != 0;
}
