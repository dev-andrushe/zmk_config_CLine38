/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include "../src/slow_zoom_logic.h"

static const struct slow_zoom_config cfg = {.multiplier = 1, .divisor = 8, .ctrl_settle_ms = 40};

int main(void) {
    struct slow_zoom_state s;
    struct slow_zoom_result r;
    slow_zoom_reset(&s, 0);
    assert(slow_zoom_step(&s, &cfg, 0, 8, 0).zoom == 0);
    assert(s.ctrl_started && s.direction.mode == MIXED_VERTICAL);
    assert(slow_zoom_step(&s, &cfg, 0, 0, 40).zoom == 0); /* No timer output. */
    assert(slow_zoom_step(&s, &cfg, 0, 1, 48).zoom == 1);
    assert(slow_zoom_step(&s, &cfg, 0, 7, 56).zoom == 1); /* Carries the fractional step. */
    assert(slow_zoom_step(&s, &cfg, 0, 64, 64).zoom == 8); /* No rate or one-step cap. */
    assert(slow_zoom_step(&s, &cfg, 0, -64, 72).zoom == -8);
    assert(slow_zoom_step(&s, &cfg, 0, 0, 500).zoom == 0);

    /* A faster saved ratio is applied without Layer 7's speed cap. */
    struct slow_zoom_config faster = cfg;
    faster.multiplier = 2;
    faster.divisor = 4;
    assert(slow_zoom_step(&s, &faster, 0, 16, 510).zoom == 0);
    assert(slow_zoom_step(&s, &faster, 0, 16, 550).zoom == 16);
    faster.invert = true;
    assert(slow_zoom_step(&s, &faster, 0, 16, 558).zoom == -8);

    /* Like LT7, navigation fires once at 100 counts. No repeat or zoom in
     * that stroke, even after the old recognizer's cooldown has elapsed. */
    slow_zoom_reset(&s, 0);
    assert(slow_zoom_step(&s, &cfg, 60, 0, 0).direction == 0);
    r = slow_zoom_step(&s, &cfg, 40, 0, 8);
    assert(r.direction == 1 && r.zoom == 0 && !s.ctrl_started);
    r = slow_zoom_step(&s, &cfg, 120, 0, 16);
    assert(r.direction == 0 && r.zoom == 0);
    r = slow_zoom_step(&s, &cfg, 0, 1000, 24);
    assert(r.direction == 0 && r.zoom == 0);
    r = slow_zoom_step(&s, &cfg, 0, 32, 274);
    assert(r.direction == 0 && r.zoom == 0 && s.ctrl_started);
    assert(slow_zoom_step(&s, &cfg, 0, 32, 314).zoom == 8);
    r = slow_zoom_step(&s, &cfg, -500, 64, 514);
    assert(r.zoom == 8 && r.direction == 0); /* X jitter cannot trigger navigation. */

    slow_zoom_reset(&s, 0);
    assert(slow_zoom_step(&s, &cfg, -99, 0, 0).direction == 0);
    assert(slow_zoom_step(&s, &cfg, -1, 0, 8).direction == -1);
    for (int64_t now = 16; now <= 1000; now += 8) {
        r = slow_zoom_step(&s, &cfg, -200, 0, now);
        assert(r.direction == 0 && r.zoom == 0 && !s.ctrl_started);
    }
    assert(slow_zoom_step(&s, &cfg, -100, 0, 1250).direction == -1);
    slow_zoom_reset(&s, 1300); /* Releasing/re-entering also rearms. */
    assert(slow_zoom_step(&s, &cfg, 100, 0, 1300).direction == 1);

    /* Equal diagonals choose vertical, not a horizontal gesture. */
    slow_zoom_reset(&s, 0);
    r = slow_zoom_step(&s, &cfg, -100, -100, 0);
    assert(r.direction == 0 && r.zoom == 0);
    r = slow_zoom_step(&s, &cfg, -100, -1, 40);
    assert(r.direction == 0 && r.zoom == -12);

    /* Idle and layer reset discard the pending movement and fraction. */
    slow_zoom_reset(&s, 0);
    assert(slow_zoom_step(&s, &cfg, 0, 60, 0).zoom == 0);
    assert(slow_zoom_step(&s, &cfg, 0, 8, 250).zoom == 0);
    assert(slow_zoom_step(&s, &cfg, 0, 1, 290).zoom == 1);
    slow_zoom_reset(&s, 300);
    assert(slow_zoom_step(&s, &cfg, 0, -8, 300).zoom == 0);
    assert(slow_zoom_step(&s, &cfg, 0, -56, 340).zoom == -8);

    /* Reversing during Ctrl settle cannot emit the abandoned direction. */
    slow_zoom_reset(&s, 0);
    assert(slow_zoom_step(&s, &cfg, 0, 32, 0).zoom == 0);
    assert(slow_zoom_step(&s, &cfg, 0, -32, 40).zoom == -4);
    assert(slow_zoom_step(&s, &cfg, 0, -32, 48).zoom == -4);
    puts("layer 8 zoom: normal scroll ratio, Ctrl settle, no rate cap, direction lock and reset passed");
}
