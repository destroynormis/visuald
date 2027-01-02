#include <visuald.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { side = 1024, pixels = side * side, max_rows = 4096, frames = 24 };

/* Keep metadata outside the allocation so malloc's alignment is preserved. */
typedef struct {
    void *ptr;
    size_t bytes;
} block;
typedef struct {
    size_t calls, live, peak;
    block blocks[16];
} meter;

static block *slot(meter *m, void *ptr) {
    for (size_t i = 0; i < sizeof m->blocks / sizeof m->blocks[0]; ++i) {
        if (m->blocks[i].ptr == ptr) return m->blocks + i;
    }
    return NULL;
}

static void release(void *ctx, void *ptr) {
    if (!ptr) return;
    meter *m = ctx;
    block *b = slot(m, ptr);
    if (!b) abort();
    m->live -= b->bytes;
    b->ptr = NULL;
    b->bytes = 0;
    free(ptr);
}

static void *resize(void *ctx, void *ptr, size_t n) {
    meter *m = ctx;
    if (!n) {
        release(ctx, ptr);
        return NULL;
    }
    block *b = slot(m, ptr);
    if (!b) return NULL;
    void *p = realloc(ptr, n);
    if (!p) return NULL;
    ++m->calls;
    m->live = m->live - b->bytes + n;
    if (m->live > m->peak) m->peak = m->live;
    b->ptr = p;
    b->bytes = n;
    return p;
}

static void *allocate(void *ctx, size_t n) { return resize(ctx, NULL, n); }

static void put32(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

/* Literal packets with the same RGBA result for both image types. */
static rl_slice_t image(unsigned type) {
    static uint8_t bytes[13 + pixels * 3 + pixels / 8];
    const uint8_t palette[] = {1, 0, 1, 2, 3, 255};
    size_t units = type ? pixels + sizeof palette : pixels;
    size_t pos = 13;
    bytes[0] = (uint8_t)type;
    put32(bytes + 1, side | (side << 16));
    for (size_t i = 0; i < units; ++i) {
        if (i % 8 == 0) bytes[pos++] = 255;
        if (type)
            bytes[pos++] = i < sizeof palette ? palette[i] : 0;
        else {
            memcpy(bytes + pos, palette + 2, 3);
            pos += 3;
        }
    }
    put32(bytes + 5, (uint32_t)(pos - 5));
    put32(bytes + 9, (uint32_t)(type ? units : 3 * units));
    rl_slice_t s = {bytes, pos};
    return s;
}

static double elapsed(clock_t start) {
    clock_t end = clock();
    if (start == (clock_t)-1 || end == (clock_t)-1 || end <= start) return 0;
    return (double)(end - start) / CLOCKS_PER_SEC;
}

static int decode(unsigned type, unsigned rep) {
    static uint8_t sound[44 + 2 * pixels] = {1, 0, 16, 0, 68, 172, 0, 0, 255, 255, 255, 255};
    rl_slice_t s = {sound, sizeof sound};
    if (type == 2) {
        put32(sound + 20, pixels * 2);
        for (size_t i = 0; i < pixels; ++i) sound[44 + 2 * i] = (uint8_t)i;
    } else
        s = image(type);

    meter m = {0};
    rl_alloc_t alloc = {allocate, resize, release, &m};
    uint32_t hash = 2166136261u;
    int ok = 1;
    /* Check a complete result outside the timed batch. */
    clock_t start = 0;
    for (int i = 0; i <= frames; ++i) {
        if (i == 1) {
            m.calls = m.peak = 0;
            start = clock();
        }
        if (type == 2) {
            rl_audio_t a = {0};
            if (rl_nwa_decode(s, NULL, &alloc, &a) != RL_OK) return 0;
            if (!i) {
                ok = a.sample_count == pixels && a.pcm != NULL;
                for (size_t j = 0; ok && j < a.sample_count; ++j) {
                    ok = a.pcm[j] == (uint8_t)j;
                    hash = (hash ^ (uint16_t)a.pcm[j]) * 16777619u;
                }
            }
            rl_audio_free(&a);
        } else {
            rl_image_t im = {0};
            if (rl_g00_decode(s, NULL, &alloc, &im) != RL_OK) return 0;
            if (!i) {
                const uint8_t expected[] = {3, 2, 1, 255};
                ok = im.rgba_size == pixels * 4 && im.rgba != NULL;
                for (size_t j = 0; ok && j < im.rgba_size; ++j) {
                    ok = im.rgba[j] == expected[j % 4];
                    hash = (hash ^ im.rgba[j]) * 16777619u;
                }
            }
            rl_image_free(&im);
        }
        if (!ok || m.live) return 0;
    }
    double seconds = elapsed(start);
    if (!seconds) return 0;
    static const char *const names[] = {"g00-0", "g00-1", "nwa"};
    double mib = frames * pixels * (type == 2 ? 2.0 : 4.0) / 1048576;
    if (rep)
        printf("%s,%u,%d,%.6f,%.2f,%zu,%zu,%08" PRIx32 "\n", names[type], rep, frames, seconds,
               mib / seconds, m.calls, m.peak, hash);
    return 1;
}

static int lookup(unsigned rows, unsigned rep) {
    static char text[max_rows * 11 + 1];
    static uint8_t archive[4 + max_rows * 24];
    put32(archive, rows);
    for (unsigned i = 0; i < rows; ++i) {
        char *line = text + i * 11;
        unsigned key = i == rows - 2 ? 0 : i;
        if (snprintf(line, 12, "#%04u=%04u\n", key, i) != 11) return 0;
        uint8_t *entry = archive + 4 + i * 16;
        unsigned off = 4 + rows * 16 + i * 8;
        put32(entry, 8);
        put32(entry + 4, off);
        put32(entry + 8, key);
        memcpy(archive + off, "OggS", 4);
        memcpy(archive + off + 4, line + 6, 4);
    }
    meter m = {0};
    rl_alloc_t alloc = {allocate, resize, release, &m};
    rl_gameexe_t cfg = {0};
    rl_ovk_t ovk = {0};
    rl_slice_t ini = {(const uint8_t *)text, rows * 11}, src = {archive, 4 + rows * 24};
    if (rl_gameexe_parse(ini, &alloc, &cfg) != RL_OK) return 0;
    int ok = rl_ovk_open(src, &alloc, &ovk) == RL_OK;
    const unsigned ids[] = {0, rows / 2, rows - 1, rows};
    const unsigned queries = 16777216u / rows;
    for (int voice = 0; ok && voice <= 1; ++voice) {
        uint32_t hash = 2166136261u;
        size_t initial = m.live;
        m.calls = 0;
        m.peak = initial;
        clock_t start = clock();
        for (unsigned i = 0; i < queries; ++i) {
            unsigned id = ids[i % 4];
            const uint8_t *line = id == rows ? (const uint8_t *)"#none" : ini.data + 11 * id;
            rl_slice_t key = {line, 5}, value = {0};
            rl_result_t e =
                voice ? rl_ovk_find(&ovk, id, &value) : rl_gameexe_find(&cfg, key, &value);
            if (id == rows)
                ok = e == RL_ERR_NOT_FOUND;
            else {
                ok = e == RL_OK && value.data && value.size == (voice ? 8u : 4u) &&
                     !memcmp(value.data + value.size - 4, line + 6, 4);
                if (ok) hash = (hash ^ value.data[value.size - 1]) * 16777619u;
            }
            if (!ok) break;
        }
        double seconds = elapsed(start);
        if (!seconds || m.live != initial) ok = 0;
        if (ok && rep)
            printf("%s-%u,%u,%u,%.6f,-,%zu,%zu,%08" PRIx32 "\n", voice ? "ovk" : "gameexe", rows,
                   rep, queries, seconds, m.calls, m.peak - initial, hash);
    }
    rl_ovk_free(&ovk);
    rl_gameexe_free(&cfg);
    return ok && !m.live;
}

int main(void) {
    puts("case,rep,operations,seconds,output_MiB_s,alloc_calls,peak_bytes,checksum");
    for (unsigned rep = 0; rep <= 7; ++rep) {
        if (!decode(0, rep) || !decode(1, rep) || !decode(2, rep) || !lookup(16, rep) ||
            !lookup(256, rep) || !lookup(max_rows, rep)) {
            fputs("Benchmark validation or timing failed\n", stderr);
            return 1;
        }
    }
    return 0;
}
