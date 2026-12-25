
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <3ds.h>
#include "3ds_utils.h"

typedef s32 (*ctr_callback_type)(void);
static bool has_rosalina;

void check_rosalina() {
  int64_t version;
  uint32_t major;

  has_rosalina = false;

  if (!svcGetSystemInfo(&version, 0x10000, 0)) {
     major = GET_VERSION_MAJOR(version);

     if (major >= 8)
       has_rosalina = true;
  }
}

static void ctr_invalidate_ICache_kernel(void)
{
   __asm__ volatile(
      "cpsid aif\n\t"
      "mov r0, #0\n\t"
      "mcr p15, 0, r0, c7, c5, 0\n\t");
}

static void ctr_flush_DCache_kernel(void)
{
   __asm__ volatile(
      "cpsid aif\n\t"
      "mov r0, #0\n\t"
      "mcr p15, 0, r0, c7, c10, 0\n\t");

}

void ctr_invalidate_ICache(void)
{
   svcBackdoor((ctr_callback_type)ctr_invalidate_ICache_kernel);

}

void ctr_flush_DCache(void)
{
   svcBackdoor((ctr_callback_type)ctr_flush_DCache_kernel);
}


void ctr_flush_invalidate_cache(void)
{
   if (has_rosalina) {
      ctr_clear_cache();
   } else {
      ctr_flush_DCache();
      ctr_invalidate_ICache();
   }
}

float ctr_gyro_enable(void)
{
   float coeff = 0.0f;
   HIDUSER_EnableGyroscope();
   if (R_SUCCEEDED(HIDUSER_GetGyroscopeRawToDpsCoefficient(&coeff)) && coeff > 1.0f)
      return 1.0f / coeff;
   return 1.0f / 14.375f;
}

void ctr_gyro_disable(void)
{
   HIDUSER_DisableGyroscope();
}

int16_t ctr_gyro_read_raw_slot_z(void)
{
   angularRate raw = *(const volatile angularRate *)&hidSharedMem[0x5C];
   return raw.y;
}

int16_t ctr_gyro_read_ring_z(void)
{
   const volatile uint8_t *shm = (const volatile uint8_t *)hidSharedMem;
   uint32_t idx = *(const volatile uint32_t *)(shm + 0x168);
   if (idx < 32)
   {
      const volatile int16_t *entry = (const volatile int16_t *)(shm + 0x178 + idx * 6);
      return entry[2];
   }
   return ctr_gyro_read_raw_slot_z();
}

uint64_t ctr_gyro_get_tick(void)
{
   return (uint64_t)svcGetSystemTick();
}
