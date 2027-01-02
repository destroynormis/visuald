#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);
static uint32_t next(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return *state;
}
int main(int argc, char **argv) {
    unsigned seconds = argc == 2 ? (unsigned)strtoul(argv[1], NULL, 10) : 1;
    time_t start = time(NULL);
    uint32_t state = 1234567;
    uint8_t p[80512] = {0};
    const uint8_t g[] = {0, 1, 0, 1, 0, 12, 0, 0, 0, 3, 0, 0, 0, 1, 1, 2, 3};
    const uint8_t v[] = {1,  0, 0, 0, 4, 0, 0, 0, 20, 0,   0,   0,
                         47, 0, 0, 0, 0, 0, 0, 0, 79, 103, 103, 83};
    const uint8_t n[] = {1, 0, 16, 0, 68, 172, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 4};
    const uint8_t seen[] = {208, 1, 0, 0, 18, 39};
    unsigned long long runs = 0;
    do {
        size_t size = next(&state) % 512u;
        memset(p, 0, 512);
        switch (runs % 9) {
        case 0:
            memcpy(p, g, sizeof g);
            size = sizeof g;
            break;
        case 1:
            memcpy(p, v, sizeof v);
            size = sizeof v;
            break;
        case 2:
            memcpy(p, n, sizeof n);
            size = 48;
            break;
        case 3:
            memcpy(p, seen, sizeof seen);
            p[32] = 208;
            p[33] = 1;
            p[36] = 1;
            p[40] = 10;
            p[472] = 1 ^ 29;
            p[473] = 42 ^ 31;
            size = 474;
            break;
        case 4:
            memcpy(p, "#NAME=42", 8);
            size = 8;
            break;
        case 5:
            memset(p, 0, sizeof p);
            size = sizeof p;
            break;
        default:
            for (size_t i = 0; i < size; ++i) p[i] = (uint8_t)(next(&state) >> 24);
        }
        if (size) {
            unsigned mutations = (next(&state) >> 24) % 8;
            for (unsigned j = 0; j < mutations; ++j) {
                size_t index = next(&state) % size;
                p[index] ^= (uint8_t)(next(&state) >> 24);
            }
        }
        LLVMFuzzerTestOneInput(p, size);
        ++runs;
    } while (difftime(time(NULL), start) < seconds);
    printf("%llu inputs, %.0f seconds\n", runs, difftime(time(NULL), start));
    return 0;
}
