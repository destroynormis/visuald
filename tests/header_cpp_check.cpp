#include <visuald/core.h>
#include <visuald/reallive.h>
#include "visuald.h"
#include "visuald_stdio.h"
#include "test.h"
#include <cstdio>
#include <random>
#include <string>

static_assert(RL_ABI_VERSION == 1u);

int main() {
    rl_image_t image{};
    (void)image;
    CHECK(rl_abi_version() == RL_ABI_VERSION);

    // A standalone scenario with one literal and a synthetic zero mask.
    uint8_t entry[474] = {208, 1, 0, 0, 18, 39};
    visuald_reader reader{entry, sizeof entry, 0};
    uint32_t offset = 0;
    CHECK(visuald_read_u32_le(&reader, &offset) && offset == 464 && reader.pos == 4);
    entry[32] = 208;
    entry[33] = 1;
    entry[36] = 1;
    entry[40] = 10;
    entry[464] = 10;
    entry[468] = 1;
    entry[472] = 1;
    entry[473] = 42;
    rl_slice_t raw{entry, sizeof entry};
    std::random_device nonce;
    const uint8_t data[RL_SEEN_MASK_SIZE + 1u] = {};
    for (size_t n = RL_SEEN_MASK_SIZE - 1u; n <= sizeof data; ++n) {
        std::string name;
        FILE *file = nullptr;
        for (unsigned attempt = 0; !file && attempt < 16; ++attempt) {
            name = "visuald-cpp-" + std::to_string(nonce()) + ".bin";
#ifdef _MSC_VER
            if (fopen_s(&file, name.c_str(), "wbx") != 0) file = nullptr;
#else
            file = std::fopen(name.c_str(), "wbx");
#endif
        }
        CHECK(file);
        const char *path = name.c_str();
        bool written = std::fwrite(data, 1, n, file) == n;
        written = std::fclose(file) == 0 && written;
        rl_buffer_t out{};
        const auto result = rl_seen_extract_with_file(raw, path, nullptr, nullptr, &out);
        const bool valid = n == RL_SEEN_MASK_SIZE
                               ? result == RL_OK && out.size == 1 && out.data && out.data[0] == 42
                               : result == RL_ERR_SOURCE_SIZE && !out.data && !out.size;
        rl_buffer_free(&out);
        CHECK(std::remove(path) == 0);
        CHECK(written && valid);
    }
    return 0;
}
