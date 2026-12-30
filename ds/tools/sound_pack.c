// Packs 16-bit sound into the game's own compressed kind, SoundBlob in src/assets/asset_format.h:
//   sound_pack <samples: s16 mono> <rate> <new rate> <loop start or -1> <out>
#include "../../tools/asset_compiler/common.c"
#include "../../tools/asset_compiler/sound_codec.c"

#include <stdbool.h>
int main(int argc, char** argv) {
    if (argc != 6) die("usage: sound_pack in rate new_rate loop out");
    FILE* f = fopen(argv[1], "rb"); if (!f) die("cannot open %s", argv[1]);
    fseek(f, 0, SEEK_END); long n = ftell(f) / 2; rewind(f);
    int16_t* in = xmalloc(n * 2 + 2); if (fread(in, 2, n, f) != (size_t)n) die("short read"); fclose(f);
    double from = atof(argv[2]), to = atof(argv[3]); long loop = atol(argv[4]); bool loops = loop >= 0; if (!loops) loop = n;
    // whole blocks before the loop and in it; what does not loop gets silence at its end
    long first = loops ? lround(loop * to / from / SOUND_BLOCK) * SOUND_BLOCK : (long)ceil(n * to / from / SOUND_BLOCK) * SOUND_BLOCK;
    long again = loops ? lround((n - loop) * to / from / SOUND_BLOCK) * SOUND_BLOCK : 0, all = first + again;
    double cut = to < from ? 0.97 * to / from : 1; int half = (int)ceil(24 / cut);
    float* x = xmalloc(sizeof(float) * (all + 1));
    for (long k = 0; k < all; k++) {
        double t = !loops ? k * from / to : k < first ? (double)k * loop / first : loop + (double)(k - first) * (n - loop) / again; long c = (long)floor(t); double sum = 0, weight = 0;
        if (t == c && cut == 1) sum = c < n ? in[c] : 0, weight = 1;
        else for (long j = c - half + 1; j <= c + half; j++) {
            double d = t - j, w = cos(M_PI * d / (2 * half)), a = M_PI * d * cut; w *= w * (fabs(a) < 1e-9 ? 1 : sin(a) / a); weight += w;
            long s = j >= n && loops ? loop + (j - n) % (n - loop) : j; if (s >= 0 && s < n) sum += w * in[s];
        }
        x[k] = (float)((sum / weight - 128) / 256);       // sound_encode adds the 128
    }
    ByteBuffer b = {0}; double wrong = sound_encode(&b, x, all, loops ? first : all); (void)wrong;
    f = fopen(argv[5], "wb"); if (!f || fwrite(b.data, 1, b.len, f) != b.len || fclose(f)) die("cannot write %s", argv[5]);
    return 0;
}
