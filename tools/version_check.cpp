// The generated version header must match the tag-derived version.

#include "mich/version.hpp"

#include <cstdio>
#include <cstring>

int main() {
    const char* full = MICH_VERSION_FULL;
    const char* numeric = MICH_VERSION;
    if (full == nullptr || numeric == nullptr || full[0] == '\0' ||
        numeric[0] == '\0') {
        std::fprintf(stderr, "FAIL: empty version\n");
        return 1;
    }
    if (std::strncmp(full, numeric, std::strlen(numeric)) != 0) {
        std::fprintf(stderr, "FAIL: %s does not start with %s\n", full,
                     numeric);
        return 1;
    }
    int dots = 0;
    for (const char* c = numeric; *c; ++c) {
        if (*c == '.') {
            ++dots;
        } else if (*c < '0' || *c > '9') {
            std::fprintf(stderr, "FAIL: non-numeric version %s\n", numeric);
            return 1;
        }
    }
    if (dots != 2) {
        std::fprintf(stderr, "FAIL: version is not major.minor.patch: %s\n",
                     numeric);
        return 1;
    }
    std::printf("OK: version %s (%s)\n", numeric, full);
    return 0;
}
