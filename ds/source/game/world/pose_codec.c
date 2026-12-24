#define POSE_DECODE_FN IWRAM_FN
POSE_DECODE_FN static const int16_t* pose_decode(const uint8_t* descriptor, int16_t* out){
    // the packed blocks and the pose they are relative to come from the cartridge in one piece each
    static uint8_t packed_pose[sizeof(PackedPoseHeader) + FIGURE_TRANSFORM_MAX_POINTS * 6 + 16 * 8] __attribute__((aligned(4)));
    static int16_t bind_store[2][FIGURE_TRANSFORM_MAX_POINTS * 3];
    static const uint8_t* bind_key[2];
    static uint8_t bind_next;
    PackedPoseHeader header_copy;
    rom_read(&header_copy, descriptor, sizeof header_copy);
    const PackedPoseHeader* h = &header_copy;
    unsigned pose_bytes = h->point_count * 6u;
    if(h->mode == FIGURE_POSE_RAW){
        rom_read(out, descriptor + sizeof(*h), pose_bytes);
        return out;
    }
    unsigned most = pose_bytes + (h->point_count + FIGURE_POSE_BLOCK - 1) / FIGURE_POSE_BLOCK * 8 + 4;
    rom_read(packed_pose, descriptor + sizeof(*h), most);
    const uint8_t* data = packed_pose;
    const uint8_t* bind_at = descriptor + h->bind_relative;
    unsigned b = bind_key[0] == bind_at ? 0 : bind_key[1] == bind_at ? 1 : 2;
    if(b == 2){
        b = bind_next;
        bind_next ^= 1;
        rom_read(bind_store[b], bind_at, pose_bytes);
        bind_key[b] = bind_at;
    }
    const int16_t* bind = bind_store[b];
    unsigned flagged_scale = 2 + (h->mode >> 1);
    unsigned remain = h->point_count;
    int16_t* decoded = out;
    while(remain){
        const int16_t* header = (const int16_t*)(const void*)data;
        int minimum[3] = {header[0], header[1], header[2]};
        unsigned packed = (uint16_t)header[3];
        unsigned scale = (packed >> 15) * flagged_scale;
        unsigned width[3] = {packed & 31u, (packed >> 5) & 31u, (packed >> 10) & 31u};
        unsigned mask[3] = {(1u << width[0]) - 1u, (1u << width[1]) - 1u, (1u << width[2]) - 1u};
        unsigned count = remain > FIGURE_POSE_BLOCK ? FIGURE_POSE_BLOCK : remain;
        const uint32_t* words = (const uint32_t*)(const void*)(data + 8);
        uint32_t bits = 0;
        unsigned available = 0;
        for(unsigned i = 0; i < count; i++){
#define POSE_COMPONENT(axis)                                                           \
    do {                                                                               \
        unsigned w = width[axis], value;                                               \
        if(available < w){                                                            \
            uint32_t next = *words++;                                                  \
            value = (bits | (next << available)) & mask[axis];                         \
            bits = next >> (w - available);                                            \
            available += 32 - w;                                                       \
        } else {                                                                       \
            value = bits & mask[axis];                                                 \
            bits >>= w;                                                                \
            available -= w;                                                            \
        }                                                                              \
        *out++ = (int16_t)((uint16_t)*bind++ + minimum[axis] + (int)(value << scale)); \
    } while(0)
            POSE_COMPONENT(0);
            POSE_COMPONENT(1);
            POSE_COMPONENT(2);
#undef POSE_COMPONENT
        }
        data += 8 + (count * (width[0] + width[1] + width[2]) + 7) / 8;
        remain -= count;
    }
    return decoded;
}
