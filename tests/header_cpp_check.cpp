#include "visuald.h"
static_assert(RL_ABI_VERSION == 1u);

uint32_t visuald_header_cpp_check() {
    rl_image_t image{};
    rl_slice_t bytes{};
    (void)image;
    (void)bytes;
    return rl_abi_version();
}
