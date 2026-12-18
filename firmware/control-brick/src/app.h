// Control brick: the state the user interface shows and the actions it can take (implemented in main.c).

#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "audio.h"
#include "board.h"
#include "bpm_detect.h"
#include "settings.h"
#include "tempo.h"

typedef struct {
    settings_t set;
    tempo_t tempo;
    bpm_result_t det;       // the detector's latest result
    bool codec_ok;
    bool audio_running;     // blocks are arriving from the codec
    audio_stats_t audio;
    uint32_t bpm_lost;      // ADC samples the main loop was too late for
    uint32_t now_ms;
    int64_t now_us;
    uint8_t knob[PANEL_KNOBS];  // panel knobs LEVEL, FEEDBACK / DECAY, TONE, percent
    bool knobs_valid;           // read at least once
    bool tap_held;              // TAP is down: the encoder nudges the tempo
} app_t;

extern app_t app;

void app_settings_changed(void);  // apply to the master effect, display and bus; save later
void app_toggle_engaged(void);
void app_toggle_sync(void);
void app_toggle_auto(void);
void app_nudge(float delta_bpm);  // TAP held + encoder: the press that started it does not count as a tap
void app_rescan(void);
void app_pt_division(int type, int step);  // DIV- / DIV+ of a PT2399 brick type, from BTN or the menu

#endif
