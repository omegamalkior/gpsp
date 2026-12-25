#ifndef _3DS_UTILS_H
#define _3DS_UTILS_H

#include <stdbool.h>
#include <stdint.h>

void ctr_invalidate_ICache(void);
void ctr_flush_DCache(void);
void ctr_flush_invalidate_cache(void);

float ctr_gyro_enable(void);
void ctr_gyro_disable(void);
int16_t ctr_gyro_read_raw_slot_z(void);
int16_t ctr_gyro_read_ring_z(void);
uint64_t ctr_gyro_get_tick(void);

extern __attribute((weak)) unsigned int __ctr_svchax;

void check_rosalina();
void ctr_clear_cache(void);

void wait_for_input();
#define DEBUG_HOLD() do{printf("%s@%s:%d.\n",__FUNCTION__, __FILE__, __LINE__);fflush(stdout);wait_for_input();}while(0)
#define DEBUG_VAR(X) printf( "%-20s: 0x%08X\n", #X, (u32)(X))
#define DEBUG_VAR64(X) printf( #X"\r\t\t\t\t : 0x%016llX\n", (u64)(X))

#endif // _3DS_UTILS_H
