// GXM_PERF_FILTER_V1 - ne filtre que les noms de fichiers de diagnostic
#include <cstdio>
#include <cstring>
#include <cctype>

namespace {
bool containsNoCase(const char* haystack, const char* needle) {
    if (!haystack || !needle || !*needle) return false;
    for (; *haystack; ++haystack) {
        const char* a = haystack;
        const char* b = needle;
        while (*a && *b && std::tolower((unsigned char)*a) == std::tolower((unsigned char)*b)) {
            ++a;
            ++b;
        }
        if (!*b) return true;
    }
    return false;
}
bool endsNoCase(const char* s, const char* suffix) {
    if (!s || !suffix) return false;
    const size_t n = std::strlen(s), m = std::strlen(suffix);
    if (n < m) return false;
    return containsNoCase(s + n - m, suffix);
}
bool isDiagnostic(const char* path) {
    if (!path) return false;
    // PERF01: aucun journal GXM actif
    // Les autres chemins (jeux, BIOS, configurations) sont toujours ouverts normalement.
    if (std::strncmp(path, "ux0:", 4) != 0 &&
        std::strncmp(path, "uma0:", 5) != 0 &&
        std::strncmp(path, "imc0:", 5) != 0) return false;
    const char* slash = std::strrchr(path, '/');
    const char* filename = slash ? slash + 1 : path;
    if (!(endsNoCase(filename, ".txt") || endsNoCase(filename, ".log"))) return false;
    return containsNoCase(filename, "gxm") ||
           containsNoCase(filename, "pvr") ||
           containsNoCase(filename, "flycast-v11") ||
           containsNoCase(filename, "vita_boot") ||
           containsNoCase(filename, "vita-mainui") ||
           containsNoCase(filename, "vita_mainui") ||
           containsNoCase(filename, "trace") ||
           containsNoCase(filename, "debug");
}
}
extern "C" {
    FILE* __real_fopen(const char* filename, const char* mode);
    FILE* __wrap_fopen(const char* filename, const char* mode) {
        if (isDiagnostic(filename)) return nullptr;
        return __real_fopen(filename, mode);
    }
}
