/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 */

#ifndef ANI_ANDROID_VERSION_SUPPORT_H
#define ANI_ANDROID_VERSION_SUPPORT_H

#include <cctype>
#include <cstddef>

namespace ani {
namespace android_compat {

inline constexpr int kMinSupportedAndroid = 5;
inline constexpr int kAndroid10 = 10;
inline constexpr int kAndroid11 = 11;
inline constexpr int kAndroid14 = 14;
inline constexpr int kAndroid15 = 15;
inline constexpr int kAndroid16 = 16;
inline constexpr int kAndroid17 = 17;
inline constexpr int kLatestExplicitAndroid = kAndroid17;

inline int parseLeadingInt(const char *value) {
    if (value == nullptr) {
        return 0;
    }
    while (*value != '\0' && std::isspace(static_cast<unsigned char>(*value))) {
        ++value;
    }
    if (!std::isdigit(static_cast<unsigned char>(*value))) {
        return 0;
    }
    int result = 0;
    while (std::isdigit(static_cast<unsigned char>(*value))) {
        if (result < 1000) {
            result = result * 10 + (*value - '0');
        }
        ++value;
    }
    return result;
}

inline int apiLevelToAndroidMajor(int sdk) {
    switch (sdk) {
        case 21:
        case 22:
            return 5;
        case 23:
            return 6;
        case 24:
        case 25:
            return 7;
        case 26:
        case 27:
            return 8;
        case 28:
            return 9;
        case 29:
            return 10;
        case 30:
            return 11;
        case 31:
        case 32:
            return 12;
        case 33:
            return 13;
        case 34:
            return 14;
        case 35:
            return 15;
        case 36:
            return 16;
        case 37:
            return 17;
        default:
            if (sdk > 37) {
                return sdk - 20;
            }
            return 0;
    }
}

inline int detectAndroidMajor(const char *release, const char *sdk) {
    int major = parseLeadingInt(release);
    if (major > 0) {
        return major;
    }
    return apiLevelToAndroidMajor(parseLeadingInt(sdk));
}

inline bool isExplicitlySupported(int major) {
    return major >= kMinSupportedAndroid && major <= kLatestExplicitAndroid;
}

inline bool isFutureVersion(int major) {
    return major > kLatestExplicitAndroid;
}

struct MirrorSurfaceApi {
    const char *symbol;
    int arity;
};

inline constexpr MirrorSurfaceApi kMirrorSurfaceApis[] = {
    {"_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlES2_S2_", 3},
    {"_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlES2_", 2},
    {"_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlE", 1},
};

inline constexpr size_t kMirrorSurfaceApiCount =
    sizeof(kMirrorSurfaceApis) / sizeof(kMirrorSurfaceApis[0]);

inline constexpr const char *kCreateSurfaceApis[] = {
    "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjiiRKNS_2spINS_7IBinderEEERKNS_3gui13LayerMetadataEPj",
    "_ZN7android21SurfaceComposerClient13createSurfaceERKNS_7String8EjjiiRKNS_2spINS_7IBinderEEENS_3gui13LayerMetadataEPj",
};

inline constexpr size_t kCreateSurfaceApiCount =
    sizeof(kCreateSurfaceApis) / sizeof(kCreateSurfaceApis[0]);

} // namespace android_compat
} // namespace ani

#endif // ANI_ANDROID_VERSION_SUPPORT_H
