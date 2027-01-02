#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) return __LINE__;                                                              \
    } while (0)
