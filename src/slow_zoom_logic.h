/* SPDX-License-Identifier: MIT */
#pragma once
#include "mixed_scroll_logic.h"
#include "reference_scroll_logic.h"

struct slow_zoom_config {
    uint32_t multiplier, divisor;
    bool invert;
    int64_t ctrl_settle_ms;
};
struct slow_zoom_state {
    struct mixed_state direction;
    struct reference_scroll_state scale;
    int32_t frame_x, frame_y, settling_motion;
    int64_t activated_at;
    bool ctrl_started;
};
struct slow_zoom_result { int zoom, direction; };

static inline void slow_zoom_reset(struct slow_zoom_state *s, int64_t now) {
    *s = (struct slow_zoom_state){.activated_at = now};
}

/* One complete raw X/Y frame. No timers or inertia emit after motion stops. */
static inline struct slow_zoom_result
slow_zoom_step(struct slow_zoom_state *s, const struct slow_zoom_config *cfg,
               int32_t dx, int32_t dy, int64_t now) {
    static const struct mixed_config direction_cfg = {8, 100, 24, 250};
    struct slow_zoom_result out = {0};
    if (s->direction.has_motion && now - s->direction.last_motion >= direction_cfg.idle_ms) {
        s->scale = (struct reference_scroll_state){0};
        s->settling_motion = 0;
        s->ctrl_started = false;
    }
    struct mixed_result direction = mixed_step(&s->direction, &direction_cfg, dx, dy, now);
    if (s->direction.mode == MIXED_VERTICAL && !s->ctrl_started) {
        s->activated_at = now;
        s->ctrl_started = true;
    } else if (s->direction.mode != MIXED_VERTICAL) {
        s->ctrl_started = false;
    }
    out.direction = direction.direction; /* Same one-shot/rearm rule as LT7. */
    int32_t vertical = direction.scroll;
    if (!vertical) {
        return out;
    }
    /* Buffer only while Ctrl settles, then flush on a fresh Y report.
     * A reversal drops the old direction rather than replaying a stale zoom. */
    if ((s->settling_motion < 0 && vertical > 0) ||
        (s->settling_motion > 0 && vertical < 0)) {
        s->settling_motion = 0;
    }
    vertical = mixed_add(s->settling_motion, vertical);
    if (now - s->activated_at < cfg->ctrl_settle_ms) {
        s->settling_motion = vertical;
        return out;
    }
    s->settling_motion = 0;
    out.zoom = scroll_scale_step(&s->scale, vertical, cfg->multiplier, cfg->divisor,
                                 cfg->invert);
    return out;
}
