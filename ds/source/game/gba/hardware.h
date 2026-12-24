// DS replacement. Register writes land in a dummy block: the DS layer takes over what they did.
#include "ds/ds.h"
#define REG16(a)      (*(volatile uint16_t*)((uint8_t*)g_fake_io + ((a) & 0x3FE)))
#define REG32(a)      (*(volatile uint32_t*)((uint8_t*)g_fake_io + ((a) & 0x3FC)))
#define REG_DISPCNT   REG16(0x04000000)
#define REG_DMA3SAD   REG32(0x040000D4)
#define REG_DMA3DAD   REG32(0x040000D8)
#define REG_DMA3CNT   REG32(0x040000DC)
#define DMA_ENABLE    0x80000000u
#define DCNT_MODE4    0x0004
#define DCNT_BG2      0x0400
#define PAGE_SIZE     0xA000
#define BG_PALETTE    ((volatile uint16_t*)0x05000000)
#define KEY_A         0x0001
#define KEY_B         0x0002
#define KEY_SELECT    0x0004
#define KEY_START     0x0008
#define KEY_RIGHT     0x0010
#define KEY_LEFT      0x0020
#define KEY_UP        0x0040
#define KEY_DOWN      0x0080
#define KEY_R         0x0100
#define KEY_L         0x0200
#define KEY_MASK      0x03FF
#define EWRAM_BSS
#define IWRAM_CODE    __attribute__((section(".itcm.text"), target("arm")))
#define IWRAM_FN      IWRAM_CODE __attribute__((noinline))

static inline void dma3_copy32(void* dst, const void* src, uint32_t words);
static inline void dma3_fill32(void* dst, const volatile uint32_t* value, uint32_t words);
