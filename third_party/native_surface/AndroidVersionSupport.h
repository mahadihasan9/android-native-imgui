/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 *
 * Android release-version helpers and libgui symbol selection.
 * Kept dependency-free so the same header can be tested on the host.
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

// Parses the leading integer from properties such as "17", "17.0" or "17 QPR1".
// Returns 0 when the string does not start with a number (for example a codename).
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

// Maps ro.build.version.sdk to the user-visible Android major version.
// API 32 is Android 12L/12 and intentionally maps to 12.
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
            // Future releases advance the API level by one (38 -> 18, ...).
            if (sdk > 37) {
                return sdk - 20;
            }
            return 0;
    }
}

// Prefers ro.build.version.release and falls back to ro.build.version.sdk when
// the release property is empty or is a codename.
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

// Android 11-15: mirrorSurface(SurfaceControl*)
// Android 16:    mirrorSurface(SurfaceControl*, SurfaceControl*)
// Android 17+:   mirrorSurface(SurfaceControl*, SurfaceControl*, SurfaceControl*)
inline const char *mirrorSurfaceSymbol(int major) {
    if (major < kAndroid11) {
        return nullptr;
    }
    if (major >= kAndroid17) {
        return "_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlES2_S2_";
    }
    if (major == kAndroid16) {
        return "_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlES2_";
    }
    return "_ZN7android21SurfaceComposerClient13mirrorSurfaceEPNS_14SurfaceControlE";
}

inline int mirrorSurfaceArity(int major) {
    if (major < kAndroid11) {
        return 0;
    }
    if (major >= kAndroid17) {
        return 3;
    }
    if (major == kAndroid16) {
        return 2;
    }
    return 1;
}

} // namespace android_compat
} // namespace ani

#endif // ANI_ANDROID_VERSION_SUPPORT_H
