#ifdef _MSC_VER
#  define _CRT_SECURE_NO_WARNINGS
#endif
#include "visuald_stdio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <stdbool.h>

static bool read_file(const char *path, rl_slice_t *s) {
    const size_t exclusive_limit = 1073741824u;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t cap = 65536, n = 0;
    uint8_t *p = malloc(cap);
    while (p) {
        n += fread(p + n, 1, cap - n, f);
        if (ferror(f) || n >= exclusive_limit) break;
        if (feof(f)) {
            fclose(f);
            s->data = p;
            s->size = n;
            return true;
        }
        cap *= 2;
        void *tmp = realloc(p, cap);
        if (!tmp) break;
        p = tmp;
    }
    free(p);
    fclose(f);
    return false;
}
/* Called only for a stream exclusively created by create(). */
static int finish(FILE *f, const char *path, bool ok) {
    if (ferror(f)) ok = false;
    if (fclose(f) != 0) ok = false;
    if (!ok) {
        fprintf(stderr, "Output failed\n");
        if (remove(path) != 0) fprintf(stderr, "Cannot remove incomplete output: %s\n", path);
    }
    return ok ? 0 : 1;
}
static FILE *create(const char *path) {
    FILE *f = fopen(path, "wbx");
    if (!f) fprintf(stderr, "Cannot create %s (already exists or inaccessible)\n", path);
    return f;
}
static int save(const char *path, const uint8_t *p, size_t n) {
    FILE *f = create(path);
    if (!f) return 1;
    return finish(f, path, fwrite(p, 1, n, f) == n);
}
static int fail(rl_result_t e) {
    fprintf(stderr, "%s\n", rl_result_str(e));
    return 1;
}
static void le(uint8_t *p, uint32_t v, unsigned n) {
    for (unsigned i = 0; i < n; ++i, v >>= 8) p[i] = (uint8_t)v;
}
static int wave(const char *path, const rl_audio_t *a) {
    uint32_t align = a->channels * 2u;
    if (a->sample_rate > UINT32_MAX / align || a->sample_count > (UINT32_MAX - 36u) / 2)
        return fail(RL_ERR_OVERFLOW);
    uint32_t bytes = (uint32_t)a->sample_count * 2;
    uint8_t h[44] = {0};
    memcpy(h, "RIFF", 4);
    le(h + 4, 36 + bytes, 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    h[16] = 16;
    h[20] = 1;
    h[22] = (uint8_t)a->channels;
    le(h + 24, a->sample_rate, 4);
    le(h + 28, a->sample_rate * align, 4);
    h[32] = (uint8_t)align;
    h[34] = 16;
    memcpy(h + 36, "data", 4);
    le(h + 40, bytes, 4);
    FILE *f = create(path);
    if (!f) return 1;
    bool ok = fwrite(h, 1, 44, f) == 44;
    uint8_t buf[8192];
    for (size_t i = 0; ok && i < a->sample_count;) {
        size_t n = a->sample_count - i;
        if (n > 4096) n = 4096;
        for (size_t j = 0; j < n; ++j) le(buf + j * 2, (uint16_t)a->pcm[i + j], 2);
        ok = fwrite(buf, 2, n, f) == n;
        i += n;
    }
    return finish(f, path, ok);
}
static int images(const char *prefix, const rl_image_t *im) {
    for (size_t i = 0; i < (im->region_count ? im->region_count : 1); ++i) {
        char path[4096];
        const rl_g00_region_t *g = im->regions ? im->regions + i : NULL;
        int n = g ? snprintf(path, sizeof path, "%s_%zu.pam", prefix, i)
                  : snprintf(path, sizeof path, "%s.%s", prefix, im->type ? "pam" : "ppm");
        if (n < 0 || (size_t)n >= sizeof path) return fail(RL_ERR_OVERFLOW);
        uint32_t w = g ? g->width : im->width, h = g ? g->height : im->height;
        const uint8_t *p = im->rgba + (g ? g->pixel_offset : 0);
        FILE *f = create(path);
        if (!f) return 1;
        size_t count = (size_t)w * h;
        bool ok;
        if (im->type) {
            ok = fprintf(f,
                         "P7\nWIDTH %" PRIu32 "\nHEIGHT %" PRIu32
                         "\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n",
                         w, h) > 0;
            ok = ok && fwrite(p, 4, count, f) == count;
        } else {
            ok = fprintf(f, "P6\n%" PRIu32 " %" PRIu32 "\n255\n", w, h) > 0;
            for (size_t j = 0; ok && j < count; ++j) ok = fwrite(p + 4 * j, 1, 3, f) == 3;
        }
        if (finish(f, path, ok)) return 1;
        if (g)
            printf("%s x=%" PRIu32 " y=%" PRIu32 " origin=%" PRId32 ",%" PRId32 "\n", path, g->x,
                   g->y, g->origin_x, g->origin_y);
    }
    return 0;
}
static int config(rl_slice_t s, const char *key, bool info) {
    rl_gameexe_t g = {0};
    rl_result_t e = rl_gameexe_parse(s, NULL, &g);
    if (e != RL_OK) return info ? 1 : fail(e);
    size_t count = rl_gameexe_count(&g);
    if (info)
        printf("Gameexe entries=%zu\n", count);
    else if (key) {
        rl_slice_t k = {(const uint8_t *)key, strlen(key)}, v;
        e = rl_gameexe_find(&g, k, &v);
        if (e == RL_OK) {
            fwrite(v.data, 1, v.size, stdout);
            puts("");
        }
    } else
        for (size_t i = 0; i < count; ++i) {
            rl_slice_t k, v;
            e = rl_gameexe_entry(&g, i, &k, &v);
            if (e != RL_OK) break;
            fwrite(k.data, 1, k.size, stdout);
            printf(" = ");
            fwrite(v.data, 1, v.size, stdout);
            puts("");
        }
    rl_gameexe_free(&g);
    return e == RL_OK ? 0 : fail(e);
}
static int describe(rl_slice_t s) {
    rl_ovk_t o = {0};
    rl_seen_t a = {0};
    uint32_t x, y;
    uint16_t ch;
    uint8_t t;
    if (rl_ovk_open(s, NULL, &o) == RL_OK) {
        printf("OVK entries=%zu\n", rl_ovk_count(&o));
        rl_ovk_free(&o);
    } else if (rl_nwa_probe(s, &ch, &x, &y) == RL_OK)
        printf("NWA channels=%u rate=%" PRIu32 " frames=%" PRIu32 "\n", (unsigned)ch, x, y);
    else if (rl_seen_open(s, &a) == RL_OK)
        puts("Seen.txt slots=10000");
    else if (s.size >= 13 && rl_g00_probe(s, &t, &x, &y) == RL_OK)
        printf("G00 header type=%u width=%" PRIu32 " height=%" PRIu32 "\n", (unsigned)t, x, y);
    else if (s.size >= 464 && !memcmp(s.data, "\xd0\x01\x00\x00", 4))
        puts("SEEN scenario");
    else if (config(s, NULL, true))
        return fail(RL_ERR_BAD_FORMAT);
    return 0;
}
static int seen(rl_slice_t s, const char *number, const char *path, const char *mask_path) {
    rl_seen_t a = {0};
    rl_slice_t raw;
    const bool standalone = number && !strcmp(number, "-");
    rl_result_t e = standalone ? RL_OK : rl_seen_open(s, &a);
    if (!number) {
        if (e != RL_OK) return fail(e);
        for (uint32_t i = 0; i < 10000; ++i)
            if (rl_seen_get_raw(&a, i, &raw) == RL_OK)
                printf("%04" PRIu32 " %td %zu\n", i, raw.data - s.data, raw.size);
        return 0;
    }
    if (standalone)
        raw = s;
    else {
        if (e != RL_OK) return fail(e);
        size_t n = strlen(number);
        if (!n || n > 4 || strspn(number, "0123456789") != n) return fail(RL_ERR_INVALID_ARG);
        e = rl_seen_get_raw(&a, (uint32_t)strtoul(number, NULL, 10), &raw);
        if (e != RL_OK) return fail(e);
    }
    rl_buffer_t b = {0};
    e = rl_seen_extract_with_file(raw, mask_path, NULL, NULL, &b);
    if (e == RL_ERR_SOURCE_MISSING || e == RL_ERR_SOURCE_DENIED) {
        fprintf(stderr, "Cannot open SEEN mask file\n");
        return 1;
    }
    if (e == RL_ERR_SOURCE_IO) {
        fprintf(stderr, "Cannot read SEEN mask file\n");
        return 1;
    }
    if (e == RL_ERR_SOURCE_SIZE) {
        fprintf(stderr, "SEEN mask file must contain exactly %u bytes\n", RL_SEEN_MASK_SIZE);
        return 1;
    }
    if (e != RL_OK) return fail(e);
    int rc = save(path, b.data, b.size);
    rl_buffer_free(&b);
    return rc;
}
static int voice(rl_slice_t s, const char *dir) {
    rl_ovk_t o = {0};
    rl_result_t e = rl_ovk_open(s, NULL, &o);
    if (e != RL_OK) return fail(e);
    size_t count = rl_ovk_count(&o);
    int rc = 0;
    for (size_t i = 0; i < count; ++i) {
        uint32_t id;
        rl_slice_t v;
        e = rl_ovk_entry(&o, i, &id, &v);
        if (e != RL_OK) {
            rc = fail(e);
            break;
        }
        if (!dir)
            printf("%" PRIu32 " %td %zu\n", id, v.data - s.data, v.size);
        else {
            char path[4096];
            int n = snprintf(path, sizeof path, "%s/%" PRIu32 ".ogg", dir, id);
            if (n < 0 || (size_t)n >= sizeof path) {
                rc = fail(RL_ERR_OVERFLOW);
                break;
            }
            if (save(path, v.data, v.size)) {
                rc = 1;
                break;
            }
        }
    }
    rl_ovk_free(&o);
    return rc;
}
typedef enum {
    CMD_INVALID,
    CMD_INFO,
    CMD_GAMEEXE,
    CMD_G00,
    CMD_NWA,
    CMD_SEEN_LIST,
    CMD_SEEN_DUMP,
    CMD_OVK_LIST,
    CMD_OVK_EXTRACT
} command_t;

static command_t parse_command(int argc, char **argv) {
    if (argc < 3) return CMD_INVALID;
    const char *cmd = argv[1];
    if (!strcmp(cmd, "info") && argc == 3) return CMD_INFO;
    if (!strcmp(cmd, "gameexe") && (argc == 3 || (argc == 5 && !strcmp(argv[3], "--find"))))
        return CMD_GAMEEXE;
    if (!strcmp(cmd, "g00") && argc == 4) return CMD_G00;
    if (!strcmp(cmd, "nwa") && argc == 4) return CMD_NWA;
    if (!strcmp(cmd, "seen-list") && argc == 3) return CMD_SEEN_LIST;
    if (!strcmp(cmd, "seen-dump") && argc == 7 && !strcmp(argv[5], "--mask") && argv[6][0])
        return CMD_SEEN_DUMP;
    if (!strcmp(cmd, "ovk-list") && argc == 3) return CMD_OVK_LIST;
    if (!strcmp(cmd, "ovk-extract") && argc == 4) return CMD_OVK_EXTRACT;
    return CMD_INVALID;
}

static int run(command_t cmd, int argc, char **argv, rl_slice_t s) {
    if (cmd == CMD_INFO) return describe(s);
    if (cmd == CMD_GAMEEXE) return config(s, argc == 5 ? argv[4] : NULL, false);
    if (cmd == CMD_G00) {
        rl_image_t im = {0};
        rl_result_t e = rl_g00_decode(s, NULL, NULL, &im);
        if (e != RL_OK) return fail(e);
        int rc = images(argv[3], &im);
        rl_image_free(&im);
        return rc;
    }
    if (cmd == CMD_NWA) {
        rl_audio_t a = {0};
        rl_result_t e = rl_nwa_decode(s, NULL, NULL, &a);
        if (e != RL_OK) return fail(e);
        int rc = wave(argv[3], &a);
        rl_audio_free(&a);
        return rc;
    }
    if (cmd == CMD_SEEN_LIST) return seen(s, NULL, NULL, NULL);
    if (cmd == CMD_SEEN_DUMP) return seen(s, argv[3], argv[4], argv[6]);
    if (cmd == CMD_OVK_LIST) return voice(s, NULL);
    if (cmd == CMD_OVK_EXTRACT) return voice(s, argv[3]);
    return 2;
}
/* Batch validation keeps borrowed views alive until the next input. */
static int verify(int argc, char **argv) {
    const char *kind = argv[2];
    bool image = !strcmp(kind, "g00"), audio = !strcmp(kind, "nwa"),
         voicepack = !strcmp(kind, "ovk");
    if (!image && !audio && !voicepack) {
        fprintf(stderr, "Usage: rltool verify g00|nwa|ovk FILE...\n");
        return 2;
    }
    int failed = 0;
    for (int i = 3; i < argc; ++i) {
        rl_slice_t s = {0};
        if (!read_file(argv[i], &s)) {
            printf("read-error %d\n", i - 3);
            failed = 1;
            continue;
        }
        rl_result_t e;
        if (image) {
            rl_image_t im = {0};
            e = rl_g00_decode(s, NULL, NULL, &im);
            printf("g00-%u ", s.size ? (unsigned)s.data[0] : 256u);
            rl_image_free(&im);
        } else if (audio) {
            rl_audio_t a = {0};
            e = rl_nwa_decode(s, NULL, NULL, &a);
            printf("nwa ");
            rl_audio_free(&a);
        } else {
            rl_ovk_t o = {0};
            e = rl_ovk_open(s, NULL, &o);
            printf("ovk ");
            rl_ovk_free(&o);
        }
        printf("%s %d\n", rl_result_str(e), i - 3);
        if (e != RL_OK) failed = 1;
        free((void *)s.data);
    }
    return failed;
}
int main(int argc, char **argv) {
    if (argc >= 4 && !strcmp(argv[1], "verify")) return verify(argc, argv);
    int rc = 2;
    command_t cmd = parse_command(argc, argv);
    if (cmd == CMD_INVALID && argc >= 2 && !strcmp(argv[1], "seen-dump")) {
        fprintf(stderr,
                "Usage: rltool seen-dump FILE ID|- OUTPUT --mask FILE256 (exactly 256 bytes)\n");
        return 2;
    }
    if (cmd != CMD_INVALID) {
        rl_slice_t s = {0};
        if (!read_file(argv[2], &s)) {
            fprintf(stderr, "Cannot read input\n");
            return 1;
        }
        rc = run(cmd, argc, argv, s);
        free((void *)s.data);
    }
    if (rc == 2)
        fprintf(stderr,
                "rltool verify g00|nwa|ovk FILE...\nrltool "
                "info|gameexe|g00|nwa|seen-list|seen-dump|ovk-list|ovk-extract FILE [args]\n");
    return rc;
}
