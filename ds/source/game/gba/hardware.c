static inline void dma3_copy32(void* dst, const void* src, uint32_t words){ rom_read(dst, src, words * 4); }
static inline void dma3_fill32(void* dst, const volatile uint32_t* value, uint32_t words){
    uint32_t v = *value, *to = dst;
    while(words--) *to++ = v;
}
