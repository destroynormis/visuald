#include <visuald.h>
#include <stdio.h>

int main(void) {
    const uint8_t input[] = "#CAPTION = \"Sample\"\r\n";
    const uint8_t name[] = "#CAPTION";
    rl_slice_t source = {input, sizeof input - 1};
    rl_slice_t key = {name, sizeof name - 1};
    rl_gameexe_t config = {0};
    rl_slice_t value;
    rl_result_t result = rl_gameexe_parse(source, NULL, &config);
    if (result == RL_OK) result = rl_gameexe_find(&config, key, &value);
    if (result == RL_OK) {
        fwrite(value.data, 1, value.size, stdout);
        putchar('\n');
    } else {
        fprintf(stderr, "%s\n", rl_result_str(result));
    }
    rl_gameexe_free(&config);
    return result == RL_OK ? 0 : 1;
}
