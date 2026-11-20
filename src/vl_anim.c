/*
 * vl_anim.c — Easing functions, smooth transitions & critically-damped springs
 */

#include "vl_internal.h"

float ui_ease_eval(ui_ease ease, float t) {
    t = vl_clampf(t, 0.0f, 1.0f);
    switch (ease) {
        case UI_EASE_OUT_CUBIC: {
            float u = 1.0f - t;
            return 1.0f - u * u * u;
        }
        case UI_EASE_IN_OUT_CUBIC: {
            if (t < 0.5f) return 4.0f * t * t * t;
            float u = -2.0f * t + 2.0f;
            return 1.0f - (u * u * u) * 0.5f;
        }
        case UI_EASE_OUT_EXPO: {
            return (t >= 0.999f) ? 1.0f : 1.0f - vl_powf(2.0f, -10.0f * t);
        }
        case UI_EASE_OUT_BACK: {
            const float c1 = 1.70158f;
            const float c3 = c1 + 1.0f;
            float u = t - 1.0f;
            return 1.0f + c3 * u * u * u + c1 * u * u;
        }
        case UI_EASE_LINEAR:
        default:
            return t;
    }
}

float vl_step_towards(float cur, float target, float dt, float duration) {
    if (duration <= 0.0001f) return target;
    float step = dt / duration;
    if (cur < target) return vl_minf(target, cur + step);
    if (cur > target) return vl_maxf(target, cur - step);
    return target;
}

float vl_smooth_damp(float cur, float target, float dt, float speed) {
    float diff = target - cur;
    if (vl_fabsf(diff) < 0.0005f) return target;
    float alpha = 1.0f - vl_expf(-speed * dt);
    return cur + diff * vl_clampf(alpha, 0.0f, 1.0f);
}

float ui_animate(const char *id, float target, float duration_sec) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return target;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (!s) return target;

    if (ctx->accessibility.reduced_motion) {
        s->anim_init = true;
        s->anim_val = s->anim_from = s->anim_target = target;
        s->anim_vel = 0.0f;
        s->anim_elapsed = duration_sec > 0.0f ? duration_sec : 0.0f;
        return target;
    }

    if (!s->anim_init || duration_sec <= 0.001f) {
        s->anim_init = true;
        s->anim_val = target;
        s->anim_from = target;
        s->anim_target = target;
        s->anim_elapsed = duration_sec;
        return target;
    }

    if (vl_fabsf(s->anim_target - target) > 0.0001f) {
        s->anim_from = s->anim_val;
        s->anim_target = target;
        s->anim_elapsed = 0.0f;
    }

    s->anim_elapsed = vl_minf(duration_sec, s->anim_elapsed + ctx->dt);
    float t = s->anim_elapsed / duration_sec;
    float eased = ui_ease_eval(UI_EASE_OUT_CUBIC, t);
    s->anim_val = vl_lerpf(s->anim_from, s->anim_target, eased);
    return s->anim_val;
}

/* Semi-implicit sub-stepped damped harmonic spring (stable at any framerate) */
float ui_spring(const char *id, float target, float stiffness, float damping) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return target;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (!s) return target;

    if (stiffness <= 0.0f) stiffness = 340.0f;
    if (damping <= 0.0f)   damping   = 26.0f;

    if (ctx->accessibility.reduced_motion) {
        s->anim_init = true;
        s->anim_val = target;
        s->anim_vel = 0.0f;
        s->anim_target = target;
        return target;
    }

    if (!s->anim_init) {
        s->anim_init = true;
        s->anim_val = target;
        s->anim_vel = 0.0f;
        return target;
    }

    /* Sub-step in <= 4ms increments for unconditional stability */
    float rem = ctx->dt;
    while (rem > 0.0f) {
        float h = vl_minf(rem, 0.004f);
        float disp = s->anim_val - target;
        float accel = -stiffness * disp - damping * s->anim_vel;
        s->anim_vel += accel * h;
        s->anim_val += s->anim_vel * h;
        rem -= h;
    }

    if (vl_fabsf(s->anim_val - target) < 0.0005f && vl_fabsf(s->anim_vel) < 0.002f) {
        s->anim_val = target;
        s->anim_vel = 0.0f;
    }
    return s->anim_val;
}

ui_color ui_animate_color(const char *id, ui_color target, float duration_sec) {
    ui_ctx *ctx = vl_ctx();
    if (!ctx) return target;
    vl_widget_state *s = vl_state_get(ctx, vl_id(id), true);
    if (!s) return target;

    if (ctx->accessibility.reduced_motion) {
        s->col_init = true;
        s->col_cur = target;
        return target;
    }

    if (!s->col_init || duration_sec <= 0.001f) {
        s->col_init = true;
        s->col_cur = target;
        return target;
    }

    float speed = 6.0f / duration_sec;
    float alpha = 1.0f - vl_expf(-speed * ctx->dt);
    s->col_cur = ui_mix(s->col_cur, target, alpha);
    return s->col_cur;
}
