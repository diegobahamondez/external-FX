// Control brick: delay servo of a PT2399 brick. See pt_servo.h.

#include "pt_servo.h"

#include <math.h>
#include <string.h>

#define CAL_LOW 400
#define CAL_HIGH 3700
#define ON_TARGET 0.003f     // 0.3 %
#define MIN_DELTA_MS 0.5f    // the two calibration delays must differ by this much, or the DAC does nothing
#define MAX_STEP_CODES 1200  // limit one secant step
#define PT_MIN_MS 25.0f      // below this the PT2399's distortion rises sharply (datasheet); keep above
#define RANGE_MARGIN 0.98f

void pt_servo_init(pt_servo_t *s) {
    memset(s, 0, sizeof(*s));
    s->state = PT_SERVO_CAL_LOW;
    s->cal_code[0] = CAL_LOW;
    s->cal_code[1] = CAL_HIGH;
    s->code = CAL_LOW;
}

float pt_delay_ms_from_count(uint32_t count, uint32_t gate_us) {
    if (count == 0 || gate_us == 0) {
        return 0.0f;
    }
    float f_clk_mhz = PT_CLK_DIVIDER * (float)count / (float)gate_us;  // edges per microsecond = MHz
    return PT2399_MS_TIMES_MHZ / f_clk_mhz;
}

float pt_target_ms(const pt_servo_t *s, float bpm, float beats) {
    if (bpm <= 0.0f || beats <= 0.0f) {
        return 0.0f;
    }
    float ms = 60000.0f / bpm * beats;
    float hi = s->max_ms > 0.0f ? s->max_ms * RANGE_MARGIN : 300.0f;
    float lo = s->min_ms > PT_MIN_MS ? s->min_ms / RANGE_MARGIN : PT_MIN_MS;
    while (ms > hi) {
        ms *= 0.5f;  // keeps the rhythm, as the DSP bricks do (ICD-3)
    }
    while (ms < lo && ms * 2.0f <= hi) {
        ms *= 2.0f;
    }
    return ms;
}

void pt_servo_set_target(pt_servo_t *s, float target_ms) {
    if (fabsf(target_ms - s->target_ms) > ON_TARGET * 0.5f * target_ms) {
        s->settled = 0;
        s->on_target = false;
    }
    s->target_ms = target_ms;
}

static uint16_t clamp_code(float c) {
    if (c < 0.0f) {
        return 0;
    }
    if (c > (float)PT_DAC_MAX) {
        return PT_DAC_MAX;
    }
    return (uint16_t)(c + 0.5f);
}

uint16_t pt_servo_measured(pt_servo_t *s, float ms) {
    s->measured_ms = ms;
    switch (s->state) {
        case PT_SERVO_CAL_LOW:
            if (ms <= 0.0f) {
                s->state = PT_SERVO_FAULT;
                return s->code;
            }
            s->cal_ms[0] = ms;
            s->state = PT_SERVO_CAL_HIGH;
            s->code = s->cal_code[1];
            return s->code;

        case PT_SERVO_CAL_HIGH:
            if (ms <= 0.0f || fabsf(ms - s->cal_ms[0]) < MIN_DELTA_MS) {
                s->state = PT_SERVO_FAULT;
                return s->code;
            }
            s->cal_ms[1] = ms;
            s->min_ms = fminf(s->cal_ms[0], s->cal_ms[1]);
            s->max_ms = fmaxf(s->cal_ms[0], s->cal_ms[1]);
            s->slope = (s->cal_ms[1] - s->cal_ms[0]) / (float)(s->cal_code[1] - s->cal_code[0]);
            s->last_code = s->code;
            s->last_ms = ms;
            s->have_last = true;
            s->state = PT_SERVO_TRACK;
            break;  // first tracking step below

        case PT_SERVO_TRACK:
            if (ms <= 0.0f) {
                s->state = PT_SERVO_FAULT;
                return s->code;
            }
            // refine the slope from the last two points when they are far enough apart
            if (s->have_last && s->code != s->last_code) {
                float dc = (float)s->code - (float)s->last_code;
                float sl = (ms - s->last_ms) / dc;
                if (fabsf(dc) >= 16.0f && sl * s->slope > 0.0f) {
                    s->slope = sl;
                }
            }
            s->last_code = s->code;
            s->last_ms = ms;
            s->have_last = true;
            // the calibration range grows when tracking reaches further
            if (ms < s->min_ms) {
                s->min_ms = ms;
            }
            if (ms > s->max_ms) {
                s->max_ms = ms;
            }
            break;

        case PT_SERVO_FAULT:
        default:
            return s->code;
    }

    if (s->target_ms <= 0.0f) {
        return s->code;
    }
    float err = s->target_ms - ms;
    if (fabsf(err) <= ON_TARGET * s->target_ms) {
        s->on_target = true;
        if (s->settled < 255) {
            s->settled++;
        }
        return s->code;
    }
    s->on_target = false;
    s->settled = 0;
    float step = err / s->slope;
    if (step > MAX_STEP_CODES) {
        step = MAX_STEP_CODES;
    }
    if (step < -MAX_STEP_CODES) {
        step = -MAX_STEP_CODES;
    }
    if (fabsf(step) < 1.0f) {
        step = step > 0.0f ? 1.0f : -1.0f;
    }
    s->code = clamp_code((float)s->code + step);
    return s->code;
}
