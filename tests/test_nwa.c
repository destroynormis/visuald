#include <visuald/reallive.h>
#include <string.h>
#include "test.h"

static int compressed_mono8(void) {
    /* One level-0 block, no RLE, two samples. Codes are packed LSB first. */
    static const struct {
        uint8_t block[4], length;
        int16_t first, second;
    } cases[] = {
        {{0x64, 0xb8, 0x3f}, 3, 25600, 25600},      /* hold, exponent 7 with +127 */
        {{0x80, 0x78}, 2, INT16_MIN, 0},            /* hold, reset */
        {{0xff, 0x00}, 2, -256, -256},              /* two holds */
        {{0x00, 0x89, 0x00}, 3, -2048, -2048},      /* subtract 1 << 3, hold */
        {{0x64, 0x17, 0x90, 0x00}, 4, 25600, 27648} /* 12-bit code, then add 8 */
    };
    uint8_t file[52] = {1, 0, 8, 0, 0x44, 0xac};
    file[16] = 1;
    file[20] = file[28] = file[32] = file[36] = 2;
    file[44] = 48;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        rl_audio_t a = {0};
        memcpy(file + 48, cases[i].block, cases[i].length);
        file[24] = (uint8_t)(48u + cases[i].length);
        rl_slice_t s = {file, file[24]};
        CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_OK);
        CHECK(a.channels == 1 && a.sample_count == 2 && a.frame_count == 2 &&
              a.bits_per_sample == 16);
        CHECK(a.pcm[0] == cases[i].first && a.pcm[1] == cases[i].second);
        rl_audio_free(&a);
        /* Keep the header consistent so truncation reaches the bit reader. */
        --file[24];
        --s.size;
        CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_ERR_TRUNCATED && !a.pcm);
    }
    return 0;
}

static int compressed_stereo16_blocks(void) {
    /* Level 0, no RLE: two frames in the first block, one in the last.
       Each block has two little-endian seeds followed by zero (hold) codes. */
    uint8_t file[63] = {2, 0, 16, 0, 0x44, 0xac};
    file[16] = 2;  /* blocks */
    file[20] = 12; /* unpacked bytes */
    file[24] = 63; /* packed file size */
    file[28] = 6;  /* interleaved samples */
    file[32] = 4;  /* samples in full block */
    file[36] = 2;  /* samples in last block */
    file[44] = 52;
    file[48] = 58;
    const uint8_t blocks[] = {
        0xe8, 0x03, 0x18, 0xfc, 0, 0, /* seeds 1000, -1000; four holds */
        0x2c, 0x01, 0x44, 0xfd, 0     /* seeds 300, -700; two holds */
    };
    const int16_t expected[] = {1000, -1000, 1000, -1000, 300, -700};
    memcpy(file + 52, blocks, sizeof blocks);

    rl_slice_t s = {file, sizeof file};
    uint16_t channels;
    uint32_t rate, frames;
    CHECK(rl_nwa_probe(s, &channels, &rate, &frames) == RL_OK);
    CHECK(channels == 2 && rate == 44100 && frames == 3);
    rl_audio_t a = {0};
    CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_OK);
    CHECK(a.channels == 2 && a.sample_rate == 44100 && a.bits_per_sample == 16);
    CHECK(a.sample_count == 6 && a.frame_count == 3);
    CHECK(!memcmp(a.pcm, expected, sizeof expected));
    rl_audio_free(&a);
    return 0;
}

int main(void) {
    CHECK(compressed_stereo16_blocks() == 0);
    CHECK(compressed_mono8() == 0);
    uint8_t p[51] = {1, 0, 16, 0, 0x44, 0xac, 0, 0, 255, 255, 255, 255};
    p[20] = 4;
    p[45] = 128;
    p[46] = 255;
    p[47] = 127;
    rl_slice_t s = {p, 48};
    rl_audio_t a = {0};
    CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_OK);
    CHECK(a.frame_count == 2 && a.pcm[0] == INT16_MIN && a.pcm[1] == INT16_MAX);
    rl_audio_free(&a);
    memset(p + 8, 0, sizeof p - 8);
    p[16] = 1;
    p[20] = 2;
    p[24] = 51;
    p[28] = 1;
    p[32] = 1;
    p[36] = 1;
    p[44] = 48;
    p[48] = 5;
    p[50] = 9;
    for (size_t i = 0; i < 51; ++i) {
        s.size = i;
        CHECK(rl_nwa_decode(s, NULL, NULL, &a) != RL_OK);
    }
    s.size = 51;
    CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_OK && a.pcm[0] == 13);
    rl_audio_free(&a);
    p[44] = 255;
    CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_ERR_BAD_FORMAT);
    memset(p + 16, 255, 4);
    CHECK(rl_nwa_decode(s, NULL, NULL, &a) == RL_ERR_BAD_FORMAT);
    return 0;
}
