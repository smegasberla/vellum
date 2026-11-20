/*
 * pulselab_app.h — PULSE LAB (Reactor & Vitals · MK IV)
 *
 * Cartoon Sci-Fi Motion Telemetry Demo built 100% natively in ISO C99 on Vellum UI.
 * Portable across standalone zero-dependency Linux (X11 + PlutoVG), SDL2 + Cairo,
 * and freestanding WebAssembly + Canvas2D.
 */

#ifndef PULSELAB_APP_H
#define PULSELAB_APP_H

#include "vellum.h"

typedef struct pulselab_app {
    /* Global animation clock & simulation state */
    float time;
    float beat_phase;
    int   sys_state;       /* 0 = NOMINAL, 1 = SURGING, 2 = COOLING */
    float surge_energy;    /* Smooth 0..1 surge bloom intensity */

    /* Header pill toggles */
    int   unit_idx;        /* 0 = UNIT 07, 1 = UNIT 08, 2 = UNIT 09, 3 = UNIT 01 */
    int   hz_idx;          /* 0 = 30 HZ, 1 = 60 HZ, 2 = 120 HZ */
    float robot_hop;       /* Triggered happy hop timer */
    float badge_kick;      /* Triggered NEW sticker wiggle timer */

    /* Style / feature chips */
    bool  chip_cartoon;    /* Bold ink rims & glossy cartoon specular highlights */
    bool  chip_scifi;      /* Blueprint grid & ambient volumetric glows */
    bool  chip_motion;     /* Live procedural motion (fireflies, waves, orbit, pulse) */

    /* Top 4 dial modes (click any dial to cycle its mode!) */
    int   oxy_mode;
    int   trq_mode;
    int   syn_mode;
    int   orb_mode;
    float orbit_angle;

    /* Bottom telemetry targets */
    float reactor_pct;     /* Default 56% (scrubbable via bar or Cool Down / Surge Core) */
    float vitality;        /* Default 74 */
    float bpm;             /* Default 72 BPM */
    int   o2_vital;        /* Default 98% */
    int   core_deg;        /* Default 72 deg */
    float signal_dbm;      /* Default -42 dBm */
    float signal_boost;
    int   stamina;         /* Default 4 (out of 6) */

    /* Live hover flags for snapshot / demo control */
    int   force_wake_card; /* -1 = normal mouse hover; 0..6 = spotlight card */

    /* Playful footer status line */
    const char *status_msg;
} pulselab_app;

void pulselab_init(pulselab_app *app);
void pulselab_frame(ui_ctx *ctx, pulselab_app *app);

#endif /* PULSELAB_APP_H */
