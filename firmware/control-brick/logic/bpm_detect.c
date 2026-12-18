// Control brick: tempo detection. See bpm_detect.h.

#include "bpm_detect.h"

#include <math.h>
#include <string.h>

#define FRAME_S (1.0f / (float)BPM_FRAME_HZ)

// time constants
#define DC_HZ 0.5f           // DC tracker of the ADC input (the stage sits on 1.65 V)
#define ACF_TAU_S 3.0f       // memory of the autocorrelation
#define ODF_MEAN_TAU_S 2.0f
#define LEVEL_TAU_S 0.3f

// signal gate, RMS ADC counts. 0 dBu is about 620 counts peak; 6 counts is about -40 dBu.
#define SIGNAL_ON_RMS 8.0f
#define SIGNAL_OFF_RMS 6.0f
#define QUIET_FRAMES_TO_LOSE (1 * BPM_FRAME_HZ)
#define ENERGY_FLOOR 16.0f   // counts^2 added before the log: ADC noise does not make onsets

// analysis
#define ANALYSIS_EVERY 50                  // frames: 0.25 s
#define MIN_FRAMES (3 * BPM_FRAME_HZ / 2)  // 1.5 s of audio before the first estimate
#define GRID_STEP_BPM 0.5f
#define PRIOR_OCTAVES 0.5f                 // width of the preference around the centre of the range
#define PRIOR_WEIGHT 0.03f                 // only a tie-breaker: the one-octave range resolves the octave
#define AGREE 0.01f                        // successive estimates within 1 %
#define CONFIDENCE_MIN 0.08f
#define ONSET_DELAY_FRAMES 1.5f            // onset strength peaks this much after the attack (smoothing)
#define PHASE_BEATS 8
#define GRID_MAX 512
#define SCORE_PERIODS 8
#define SCORE_BAR_BEATS 4
#define SCORE_BAR_WEIGHT 0.5f
#if defined(BPM_DEBUG)
float bpm_debug_q;
float bpm_debug_r[BPM_MAX_LAG + 1];
int bpm_debug_max_lag;
#endif
#define PHASE_MAX 256

// one octave each (upper end excluded), as on DJ players: within one octave a tempo and its double never compete.
// The 120 Hz BPM filter leaves mostly the kick and the bass, and with only those, hip-hop at 88 and drum and bass
// at 176 are the same rhythm: the range tells them apart.
const bpm_range_t bpm_ranges[BPM_RANGE_COUNT] = {
    {"58-115", 58.0f, 115.5f, 82.0f},
    {"78-155", 78.0f, 155.5f, 110.0f},
    {"88-175", 88.0f, 175.5f, 124.0f},
    {"98-195", 98.0f, 195.5f, 138.0f},
};

static float one_pole(float tau_s, float rate_hz) {
    return 1.0f - expf(-1.0f / (tau_s * rate_hz));
}

static float lambda_acf;
static float a_dc, a_mean, a_level;

void bpm_set_range(bpm_detect_t *d, const bpm_range_t *range) {
    d->range = *range;
    d->est_n = 0;
    d->result.locked = false;
}

static void reset_history(bpm_detect_t *d) {
    memset(d->odf, 0, sizeof(d->odf));
    memset(d->x, 0, sizeof(d->x));
    memset(d->acf, 0, sizeof(d->acf));
    d->frames = 0;
    d->odf_mean = 0.0f;
    d->since_analysis = 0;
    d->est_n = 0;
    d->result.locked = false;
}

void bpm_init(bpm_detect_t *d, const bpm_range_t *range) {
    memset(d, 0, sizeof(*d));
    d->range = *range;
    d->dc = 2048.0f;
    d->log_s = logf(ENERGY_FLOOR);
    d->log_hist[0] = d->log_s;
    d->log_hist[1] = d->log_s;
    lambda_acf = expf(-1.0f / (ACF_TAU_S * (float)BPM_FRAME_HZ));
    a_dc = one_pole(1.0f / (2.0f * 3.14159265f * DC_HZ), (float)BPM_ADC_HZ);
    a_mean = one_pole(ODF_MEAN_TAU_S, (float)BPM_FRAME_HZ);
    a_level = one_pole(LEVEL_TAU_S, (float)BPM_FRAME_HZ);
    reset_history(d);
}

const bpm_result_t *bpm_result(const bpm_detect_t *d) {
    return &d->result;
}

// ---------------------------------------------------------------- helpers on the histories
// age 0 = newest frame
static inline float hist_at(const float *h, uint32_t newest, int age) {
    return h[(newest - (uint32_t)age) & (BPM_HIST - 1)];
}

static float hist_interp(const float *h, uint32_t newest, float age) {
    int a = (int)age;
    float f = age - (float)a;
    return hist_at(h, newest, a) * (1.0f - f) + hist_at(h, newest, a + 1) * f;
}

static float acf_interp(const float *r, float lag, int max_lag) {
    if (lag < 0.0f || lag > (float)(max_lag - 1)) {
        return 0.0f;
    }
    int l = (int)lag;
    float f = lag - (float)l;
    return r[l] * (1.0f - f) + r[l + 1] * f;
}

// parabola through (-1, a), (0, b), (1, c): offset of the vertex, -0.5..0.5
static float vertex(float a, float b, float c) {
    float den = a - 2.0f * b + c;
    if (den >= 0.0f) {
        return 0.0f;
    }
    float o = 0.5f * (a - c) / den;
    if (o > 0.5f) {
        o = 0.5f;
    }
    if (o < -0.5f) {
        o = -0.5f;
    }
    return o;
}

// ---------------------------------------------------------------- analysis (every 0.25 s)
// a tempo scores by the mean autocorrelation at 1 to 8 beat periods (up to two bars, as far as the lags reach):
// every genre repeats per bar, while a wrong candidate (a dotted or triplet relation, 3/4 or 4/3 of the tempo)
// misses most of its multiples
static float score_period(const float *r, float period, int max_lag, bool bar_ok) {
    float s = 0.0f;
    int used = 0;
    for (int k = 1; k <= SCORE_PERIODS; k++) {
        float lag = period * (float)k;
        if (lag > (float)(max_lag - 1)) {
            break;
        }
        s += acf_interp(r, lag, max_lag);
        used++;
    }
    if (used < 2) {
        return -1.0f;
    }
    // 4/4: the bar is four beats. Music whose beats barely show (drum and bass over a sustained bass) still
    // repeats per bar, and this picks the tempo that divides that bar by four rather than by three.
    float bar = (float)SCORE_BAR_BEATS * period;
    float bonus = bar_ok && bar <= (float)(max_lag - 1) ? SCORE_BAR_WEIGHT * acf_interp(r, bar, max_lag) : 0.0f;
    return s / (float)used + bonus;
}

static void analyse(bpm_detect_t *d) {
    // autocorrelation normalised per lag: lag l has had (frames - l) products, exponentially weighted
    static float r[BPM_MAX_LAG + 1];
    int max_lag = (int)d->frames - ANALYSIS_EVERY;
    if (max_lag > BPM_MAX_LAG) {
        max_lag = BPM_MAX_LAG;
    }
    float w0 = (1.0f - powf(lambda_acf, (float)d->frames)) / (1.0f - lambda_acf);
    if (d->acf[0] <= 0.0f || w0 <= 0.0f) {
        return;
    }
    float r0 = d->acf[0] / w0;
    for (int l = 0; l <= max_lag; l++) {
        float wl = (1.0f - powf(lambda_acf, (float)(d->frames - (uint32_t)l))) / (1.0f - lambda_acf);
        r[l] = (d->acf[l] / wl) / r0;
    }

#if defined(BPM_DEBUG)
    memcpy(bpm_debug_r, r, sizeof(bpm_debug_r));
    bpm_debug_max_lag = max_lag;
#endif
    // coarse: score every tempo on a 0.5 BPM grid
    static float grid[GRID_MAX];
    float lo = d->range.lo_bpm;
    float hi = d->range.hi_bpm;
    // the bar bonus only once the slowest tempo's bar fits the lags: never favour the faster candidates
    bool bar_ok = (float)SCORE_BAR_BEATS * 60.0f * (float)BPM_FRAME_HZ / lo <= (float)(max_lag - 1);
    int n_grid = (int)((hi - lo) / GRID_STEP_BPM) + 1;
    if (n_grid > GRID_MAX) {
        n_grid = GRID_MAX;
    }
    int best_i = 0;
    for (int i = 0; i < n_grid; i++) {
        float bpm = lo + GRID_STEP_BPM * (float)i;
        float period = 60.0f * (float)BPM_FRAME_HZ / bpm;
        float oct = log2f(bpm / d->range.centre_bpm) / PRIOR_OCTAVES;
        grid[i] = score_period(r, period, max_lag, bar_ok) + PRIOR_WEIGHT * expf(-0.5f * oct * oct);
        if (grid[i] > grid[best_i]) {
            best_i = i;
        }
    }
    float bpm0 = lo + GRID_STEP_BPM * (float)best_i;
    if (best_i > 0 && best_i < n_grid - 1) {
        bpm0 += GRID_STEP_BPM * vertex(grid[best_i - 1], grid[best_i], grid[best_i + 1]);
    }
    float period0 = 60.0f * (float)BPM_FRAME_HZ / bpm0;

    // fine: the autocorrelation peak near each multiple of the period, interpolated
    float t_sum = 0.0f;
    float w_sum = 0.0f;
    for (int k = 1; k <= 4; k++) {
        float lag = period0 * (float)k;
        int c = (int)(lag + 0.5f);
        if (c + 4 > max_lag) {
            break;
        }
        int pk = c;
        for (int l = c - 3; l <= c + 3; l++) {
            if (r[l] > r[pk]) {
                pk = l;
            }
        }
        if (r[pk] <= 0.0f) {
            continue;
        }
        float p = (float)pk + vertex(r[pk - 1], r[pk], r[pk + 1]);
        float wk = (float)k * r[pk];
        t_sum += wk * p / (float)k;
        w_sum += wk;
    }
    float period = w_sum > 0.0f ? t_sum / w_sum : period0;
    if (fabsf(period - period0) > 0.03f * period0) {
        period = period0;  // a peak of another rhythm nearby: keep the coarse value
    }
    float bpm = 60.0f * (float)BPM_FRAME_HZ / period;
    float conf = score_period(r, period, max_lag, false);
    if (conf < 0.0f) {
        conf = 0.0f;
    }

    // phase: comb of PHASE_BEATS teeth over the raw onset strength
    uint32_t newest = d->frames - 1;
    int beats = (int)((float)(BPM_HIST - 2) / period);
    if (beats > PHASE_BEATS) {
        beats = PHASE_BEATS;
    }
    int avail = (int)((float)(d->frames - 2) / period);
    if (beats > avail) {
        beats = avail;
    }
    if (beats < 1) {
        beats = 1;
    }
    static float comb[PHASE_MAX];
    int n_phase = (int)period;
    if (n_phase > PHASE_MAX) {
        n_phase = PHASE_MAX;
    }
    int best_k = 0;
    for (int ph = 0; ph < n_phase; ph++) {
        float sum = 0.0f;
        for (int m = 0; m < beats; m++) {
            sum += hist_interp(d->odf, newest, (float)ph + (float)m * period);
        }
        comb[ph] = sum;
        if (sum > comb[best_k]) {
            best_k = ph;
        }
    }
    // the comb is periodic: wrap the neighbours of the peak
    float c_prev = comb[(best_k + n_phase - 1) % n_phase];
    float c_next = comb[(best_k + 1) % n_phase];
    float best_ph = (float)best_k + vertex(c_prev, comb[best_k], c_next);
    float beat_age = best_ph + ONSET_DELAY_FRAMES;  // frames before the newest one
    float beat_frame = (float)(d->frame_index - 1) - beat_age;
    uint32_t beat_sample = (uint32_t)(beat_frame * (float)BPM_DECIM + 0.5f * (float)BPM_DECIM);

    // stability
    for (int i = BPM_ESTIMATES - 1; i > 0; i--) {
        d->est[i] = d->est[i - 1];
    }
    d->est[0] = bpm;
    if (d->est_n < BPM_ESTIMATES) {
        d->est_n++;
    }
    bool stable = d->est_n >= 3;
    for (int i = 1; i < 3 && stable; i++) {
        if (fabsf(d->est[i] - bpm) > AGREE * bpm) {
            stable = false;
        }
    }

    d->result.bpm = bpm;
    d->result.confidence = conf;
    d->result.beat_sample = beat_sample;
    d->result.locked = stable && conf >= CONFIDENCE_MIN;
}

// ---------------------------------------------------------------- per frame (200 Hz)
static bool frame(bpm_detect_t *d, float energy) {
    // signal gate: on when the smoothed level rises above SIGNAL_ON, off after 1 s of frames below SIGNAL_OFF
    d->level += a_level * (energy - d->level);
    if (sqrtf(d->level) >= SIGNAL_ON_RMS && !d->signal) {
        d->signal = true;
        d->quiet_frames = 0;
        reset_history(d);  // fresh start: the old music says nothing about the new
    }
    if (d->signal) {
        if (energy < SIGNAL_OFF_RMS * SIGNAL_OFF_RMS) {
            if (++d->quiet_frames >= QUIET_FRAMES_TO_LOSE) {
                d->signal = false;
                d->result.locked = false;
                d->level = energy;  // the smoothed level must climb again from the silence
            }
        } else {
            d->quiet_frames = 0;
        }
    }
    d->result.signal = d->signal;
    d->frame_index++;
    if (!d->signal) {
        // keep reporting (signal = false) so the tempo can switch to HOLD
        if (++d->since_analysis >= ANALYSIS_EVERY) {
            d->since_analysis = 0;
            return true;
        }
        return false;
    }

    // onset strength: rise of the smoothed log energy over 10 ms
    float lg = logf(energy + ENERGY_FLOOR);
    d->log_s += 0.5f * (lg - d->log_s);
    float rise = d->log_s - d->log_hist[1];
    d->log_hist[1] = d->log_hist[0];
    d->log_hist[0] = d->log_s;
    float odf = rise > 0.0f ? rise : 0.0f;

    d->odf_mean += a_mean * (odf - d->odf_mean);
    float xv = odf - d->odf_mean;

    uint32_t n = d->frames;
    d->odf[n & (BPM_HIST - 1)] = odf;
    d->x[n & (BPM_HIST - 1)] = xv;
    int max_l = n < BPM_MAX_LAG ? (int)n : BPM_MAX_LAG;
    float *acf = d->acf;
    const float lam = lambda_acf;
    for (int l = 0; l <= max_l; l++) {
        acf[l] = lam * acf[l] + xv * d->x[(n - (uint32_t)l) & (BPM_HIST - 1)];
    }
    d->frames = n + 1;

    // the first estimate needs two periods of the slowest tempo in the range
    uint32_t min_frames = (uint32_t)(2.0f * 60.0f * (float)BPM_FRAME_HZ / d->range.lo_bpm) + ANALYSIS_EVERY;
    if (d->frames < min_frames || d->frames < MIN_FRAMES) {
        return false;
    }
    if (++d->since_analysis < ANALYSIS_EVERY) {
        return false;
    }
    d->since_analysis = 0;
    analyse(d);
    return true;
}

bool bpm_feed(bpm_detect_t *d, uint16_t adc) {
    float v = (float)adc;
    d->dc += a_dc * (v - d->dc);
    float y = v - d->dc;
    d->frame_energy += y * y;
    d->samples++;
    if (++d->frame_fill < BPM_DECIM) {
        return false;
    }
    float e = d->frame_energy / (float)BPM_DECIM;
    d->frame_energy = 0.0f;
    d->frame_fill = 0;
    return frame(d, e);
}
