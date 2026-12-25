/* Authentic GBA Cartridge Piezo Gyroscope Emulation (NEC Tokin CG-L43, AGB-Y11)
 * Matches WarioWare: Twisted! (RZWE) 24.8 fixed-point integrator ((delta12 * 18000) >> 12)
 * at 59.72750057 Hz (0.975333 ADC counts/(deg/s) for 1:1 angle) and GBATEK hardware ADC
 * points (0x6C0 rest, 0x6DA at +27 deg/s, 0x73A at +125 deg/s, [0x354..0x9E3] op-amp rails). */
#ifndef GPSP_GBA_GYRO_H
#define GPSP_GBA_GYRO_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef _3DS
#include "3ds/3ds_utils.h"
#define CTR_SYSCLOCK_ARM11 268111856ULL
#endif

#define GBA_GYRO_CENTER_ADC      0x6C0
#define GBA_GYRO_MIN_ADC         0x354
#define GBA_GYRO_MAX_ADC         0x9E3
#define GBA_GYRO_COUNTS_PER_DPS  0.975333f
#define GBA_GYRO_DEADZONE_DPS    0.65f
#define GBA_GYRO_REJOIN_DPS      2.00f
#define GBA_GYRO_POLE_TAU_SEC    0.0042f
#define GBA_GYRO_LINEAR_KNEE_DPS 550.0f

struct GpspGbaGyroFilter {
  float dps_per_lsb;
  float lp1_dps;
  float lp2_dps;
  uint64_t last_tick;
  uint16_t cached_adc12;
  bool filter_init;
  bool hw_gyro_active;
};

static inline void gpsp_gyro_reset_filter(struct GpspGbaGyroFilter *st)
{
  if (st->dps_per_lsb <= 0.0f)
    st->dps_per_lsb = 1.0f / 14.375f;
  st->lp1_dps = 0.0f;
  st->lp2_dps = 0.0f;
  st->last_tick = 0;
  st->cached_adc12 = GBA_GYRO_CENTER_ADC;
  st->filter_init = false;
}

static inline uint16_t gpsp_gyro_dps_to_adc12(struct GpspGbaGyroFilter *st, float raw_dps, float dt_sec, bool force_snap)
{
  float abs_raw = fabsf(raw_dps);
  if (abs_raw <= GBA_GYRO_DEADZONE_DPS)
  {
    raw_dps = 0.0f;
  }
  else if (abs_raw < GBA_GYRO_REJOIN_DPS)
  {
    float scaled = (abs_raw - GBA_GYRO_DEADZONE_DPS) *
                   (GBA_GYRO_REJOIN_DPS / (GBA_GYRO_REJOIN_DPS - GBA_GYRO_DEADZONE_DPS));
    raw_dps = (raw_dps > 0.0f) ? scaled : -scaled;
  }

  if (!st->filter_init || force_snap || dt_sec > 0.5f || dt_sec <= 0.0f)
  {
    st->lp1_dps = raw_dps;
    st->lp2_dps = raw_dps;
    st->filter_init = true;
  }
  else
  {
    float alpha = dt_sec / (GBA_GYRO_POLE_TAU_SEC + dt_sec);
    st->lp1_dps += alpha * (raw_dps - st->lp1_dps);
    st->lp2_dps += alpha * (st->lp1_dps - st->lp2_dps);
  }

  float rate = st->lp2_dps;
  float mag = fabsf(rate);
  float lin_counts = GBA_GYRO_LINEAR_KNEE_DPS * GBA_GYRO_COUNTS_PER_DPS;
  float counts;
  if (mag <= GBA_GYRO_LINEAR_KNEE_DPS)
  {
    counts = mag * GBA_GYRO_COUNTS_PER_DPS;
  }
  else
  {
    float rail = (rate >= 0.0f)
                 ? (float)(GBA_GYRO_MAX_ADC - GBA_GYRO_CENTER_ADC)
                 : (float)(GBA_GYRO_CENTER_ADC - GBA_GYRO_MIN_ADC);
    float excess = (mag - GBA_GYRO_LINEAR_KNEE_DPS) * GBA_GYRO_COUNTS_PER_DPS;
    float headroom = rail - lin_counts;
    counts = lin_counts + (excess * headroom) / (excess + headroom);
  }

  float signed_counts = (rate >= 0.0f) ? counts : -counts;
  int32_t adc12 = GBA_GYRO_CENTER_ADC +
                  (int32_t)(signed_counts >= 0.0f ? (signed_counts + 0.5f) : (signed_counts - 0.5f));
  if (adc12 < GBA_GYRO_MIN_ADC)
    adc12 = GBA_GYRO_MIN_ADC;
  else if (adc12 > GBA_GYRO_MAX_ADC)
    adc12 = GBA_GYRO_MAX_ADC;

  st->cached_adc12 = (uint16_t)adc12;
  return st->cached_adc12;
}

#ifdef _3DS
static inline void gpsp_ctr_gyro_set_enabled(struct GpspGbaGyroFilter *st, bool want_gyro)
{
  if (want_gyro && !st->hw_gyro_active)
  {
    st->dps_per_lsb = ctr_gyro_enable();
    gpsp_gyro_reset_filter(st);
    st->hw_gyro_active = true;
  }
  else if (!want_gyro && st->hw_gyro_active)
  {
    ctr_gyro_disable();
    st->hw_gyro_active = false;
    gpsp_gyro_reset_filter(st);
  }
}

static inline uint16_t gpsp_ctr_gyro_sample_raw_adc12(void)
{
  int16_t raw_z = ctr_gyro_read_raw_slot_z();
  int32_t adc = ((int32_t)raw_z >> 4) + 0x700;
  if (adc < 0x001)
    adc = 0x001;
  else if (adc > 0xFFE)
    adc = 0xFFE;
  return (uint16_t)adc;
}

static inline uint16_t gpsp_ctr_gyro_sample_1to1_adc12(struct GpspGbaGyroFilter *st)
{
  int16_t raw_z = ctr_gyro_read_ring_z();
  uint64_t now = ctr_gyro_get_tick();
  uint64_t elapsed = now - st->last_tick;
  if (st->filter_init && elapsed < (CTR_SYSCLOCK_ARM11 / 4000ULL))
    return st->cached_adc12;

  if (st->dps_per_lsb <= 0.0f)
    st->dps_per_lsb = 1.0f / 14.375f;

  float raw_dps = (float)raw_z * st->dps_per_lsb;
  bool force_snap = (!st->filter_init || elapsed > (CTR_SYSCLOCK_ARM11 / 2ULL));
  float dt_sec = force_snap ? 0.0f : ((float)elapsed * (1.0f / (float)CTR_SYSCLOCK_ARM11));
  st->last_tick = now;
  return gpsp_gyro_dps_to_adc12(st, raw_dps, dt_sec, force_snap);
}
#endif

#endif
