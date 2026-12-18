/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 *
 * Real ESP / aimbot example for an offline Unity IL2CPP game (Sniper 3D).
 *
 * How it works:
 *   1. Find the game process (default: com.fungames.sniper3d).
 *   2. Attach with KittyMemoryEx (external, no injection) and resolve
 *      libil2cpp.so.
 *   3. A background reader briefly ptrace-attaches to the game's main thread
 *      to call Transform.get_position and Camera.WorldToScreenPoint, then
 *      restores the thread state and detaches. Nothing is left in the game.
 *   4. Real enemy positions are projected to the overlay for ESP. While
 *      aimbot is enabled, small swipes are sent through a virtual touch
 *      device (uinput) to move the player's aim toward the nearest enemy.
 *      Touch rotation follows the display rotation automatically (override
 *      with ANI_TOUCH_ROTATION only if a device needs it).
 *
 * Target-specific offsets below match the dumped arm64 libil2cpp.so used for
 * this example. They are not universal across game versions.
 */

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <signal.h>
#include <string>
#include <thread>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <linux/elf.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <sys/ioctl.h>
#include <sys/ptrace.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>

#include "ani/ani.h"

#ifndef NT_FPREGSET
#define NT_FPREGSET 2
#endif

namespace {

constexpr const char *kDefaultPackage = "com.fungames.sniper3d";

// Offsets / RVAs for the target build of libil2cpp.so (arm64-v8a).
constexpr uintptr_t kRvaLevelControllerClass = 0x8345AD0;
constexpr uintptr_t kRvaLevelControllerGetCamera = 0x3AE2D74;
constexpr uintptr_t kRvaWorldToScreenPoint = 0x75393F0;
constexpr uintptr_t kRvaTransformGetPosition = 0x7599074;
constexpr uintptr_t kRvaScreenGetWidth = 0x75459A0;
constexpr uintptr_t kRvaScreenGetHeight = 0x75459C8;
constexpr uintptr_t kRvaTrap = 0x3B114E0; // unused PersonTarget.OnDrawGizmos

struct Enemy {
    uintptr_t person = 0;
    float head_x = 0.0f;
    float head_y = 0.0f;
    float body_x = 0.0f;
    float body_y = 0.0f;
    float feet_y = 0.0f;
    float distance = 0.0f;
};

struct Snapshot {
    std::vector<Enemy> enemies;
    bool valid = false;
};

struct fpsimd_state {
    uint64_t vregs[64];
    uint32_t fpsr;
    uint32_t fpcr;
};

static inline bool isHeapPtr(uintptr_t v) {
    return v >= 0x7000000000ULL && v < 0x8000000000ULL;
}

// Temporarily stops the game's main thread, makes a few JNI-free IL2CPP calls
// by planting a BRK return trap in an unused editor method, then restores
// every register and instruction before detaching.
class RemoteCaller {
public:
    bool begin(pid_t pid, uintptr_t mod_base) {
        if (pid <= 0 || mod_base == 0) {
            return false;
        }
        char path[64];
        std::snprintf(path, sizeof(path), "/proc/%d/mem", pid);
        int fd = open(path, O_RDONLY);
        if (fd < 0) {
            return false;
        }
        tid_ = pid;
        base_ = mod_base;
        memfd_ = fd;
        if (ptrace(PTRACE_ATTACH, tid_, nullptr, nullptr) != 0) {
            closeFd();
            return false;
        }
        int status = 0;
        if (waitpid(tid_, &status, __WALL) < 0 || !WIFSTOPPED(status)) {
            cleanup(false);
            return false;
        }
        attached_ = true;
        if (getRegs(&orig_regs_) != 0 || getFp(&orig_fp_) != 0) {
            cleanup(true);
            return false;
        }
        trap_addr_ = base_ + kRvaTrap;
        errno = 0;
        orig_trap_ = ptrace(PTRACE_PEEKTEXT, tid_, reinterpret_cast<void *>(trap_addr_), nullptr);
        if (errno != 0) {
            cleanup(true);
            return false;
        }
        if (ptrace(PTRACE_POKETEXT, tid_, reinterpret_cast<void *>(trap_addr_),
                   reinterpret_cast<void *>(0xD4200000UL)) != 0) {
            cleanup(true);
            return false;
        }
        trap_set_ = true;
        return true;
    }

    ~RemoteCaller() { end(); }

    void end() {
        if (!attached_) {
            closeFd();
            return;
        }
        if (trap_set_) {
            ptrace(PTRACE_POKETEXT, tid_, reinterpret_cast<void *>(trap_addr_),
                   reinterpret_cast<void *>(static_cast<uintptr_t>(orig_trap_)));
            trap_set_ = false;
        }
        setRegs(&orig_regs_);
        setFp(&orig_fp_);
        ptrace(PTRACE_DETACH, tid_, nullptr, nullptr);
        attached_ = false;
        closeFd();
    }

    int call(uintptr_t rva, uint64_t x0, const float *fargs, int nf,
             uint64_t *out_x, float *out_f3) {
        if (!attached_ || !trap_set_) {
            return -1;
        }
        struct user_pt_regs regs = orig_regs_;
        struct fpsimd_state fp = orig_fp_;
        regs.regs[0] = x0;
        regs.regs[1] = 0;
        regs.regs[2] = 0;
        for (int i = 0; i < nf && i < 4 && fargs; ++i) {
            uint32_t bits = 0;
            std::memcpy(&bits, &fargs[i], sizeof(bits));
            const int reg = i * 2;
            fp.vregs[reg] = (fp.vregs[reg] & ~0xffffffffULL) | bits;
        }
        regs.regs[30] = trap_addr_;
        regs.pc = base_ + rva;
        if (setRegs(&regs) != 0 || setFp(&fp) != 0) {
            return -2;
        }
        if (ptrace(PTRACE_CONT, tid_, nullptr, nullptr) != 0) {
            return -3;
        }
        int status = 0;
        pid_t waited = 0;
        do {
            waited = waitpid(tid_, &status, __WALL);
        } while (waited < 0 && errno == EINTR);
        if (waited < 0 || !WIFSTOPPED(status) || WSTOPSIG(status) != SIGTRAP) {
            siginfo_t si{};
            struct user_pt_regs bad{};
            getRegs(&bad);
            const bool have_si = ptrace(PTRACE_GETSIGINFO, tid_, nullptr, &si) == 0;
            LOGW("remote wait failed status=%#x sig=%d rva=%#llx origpc=%#llx pc=%#llx sp=%#llx lr=%#llx x0=%#llx si_addr=%p",
                 status, WIFSTOPPED(status) ? WSTOPSIG(status) : -1,
                 (unsigned long long)rva, (unsigned long long)orig_regs_.pc,
                 (unsigned long long)bad.pc, (unsigned long long)bad.sp,
                 (unsigned long long)bad.regs[30], (unsigned long long)bad.regs[0],
                 have_si ? si.si_addr : nullptr);
            return -4;
        }
        struct user_pt_regs out_regs{};
        struct fpsimd_state out_fp{};
        if (getRegs(&out_regs) != 0 || getFp(&out_fp) != 0) {
            return -5;
        }
        if (out_x) {
            *out_x = out_regs.regs[0];
        }
        if (out_f3) {
            for (int i = 0; i < 3; ++i) {
                std::memcpy(&out_f3[i], &out_fp.vregs[i * 2], sizeof(float));
            }
        }
        return 0;
    }

    uint64_t read64(uintptr_t addr) const {
        uint64_t value = 0;
        return pread(memfd_, &value, sizeof(value), static_cast<off_t>(addr)) ==
                       static_cast<ssize_t>(sizeof(value))
                   ? value
                   : 0;
    }

    uint32_t read32(uintptr_t addr) const {
        uint32_t value = 0;
        return pread(memfd_, &value, sizeof(value), static_cast<off_t>(addr)) ==
                       static_cast<ssize_t>(sizeof(value))
                   ? value
                   : 0;
    }

    uint8_t read8(uintptr_t addr) const {
        uint8_t value = 0;
        return pread(memfd_, &value, sizeof(value), static_cast<off_t>(addr)) ==
                       static_cast<ssize_t>(sizeof(value))
                   ? value
                   : 0;
    }

private:
    int tid_ = 0;
    int memfd_ = -1;
    uintptr_t base_ = 0;
    uintptr_t trap_addr_ = 0;
    long orig_trap_ = 0;
    bool attached_ = false;
    bool trap_set_ = false;
    struct user_pt_regs orig_regs_{};
    struct fpsimd_state orig_fp_{};

    int getRegs(struct user_pt_regs *regs) const {
        struct iovec iov = {regs, sizeof(*regs)};
        return ptrace(PTRACE_GETREGSET, tid_, reinterpret_cast<void *>(NT_PRSTATUS), &iov);
    }

    int setRegs(struct user_pt_regs *regs) const {
        struct iovec iov = {regs, sizeof(*regs)};
        return ptrace(PTRACE_SETREGSET, tid_, reinterpret_cast<void *>(NT_PRSTATUS), &iov);
    }

    int getFp(struct fpsimd_state *fp) const {
        struct iovec iov = {fp, sizeof(*fp)};
        return ptrace(PTRACE_GETREGSET, tid_, reinterpret_cast<void *>(NT_FPREGSET), &iov);
    }

    int setFp(struct fpsimd_state *fp) const {
        struct iovec iov = {fp, sizeof(*fp)};
        return ptrace(PTRACE_SETREGSET, tid_, reinterpret_cast<void *>(NT_FPREGSET), &iov);
    }

    void closeFd() {
        if (memfd_ >= 0) {
            close(memfd_);
            memfd_ = -1;
        }
    }

    void cleanup(bool restore) {
        if (restore && trap_set_) {
            ptrace(PTRACE_POKETEXT, tid_, reinterpret_cast<void *>(trap_addr_),
                   reinterpret_cast<void *>(static_cast<uintptr_t>(orig_trap_)));
            trap_set_ = false;
        }
        if (attached_) {
            if (restore) {
                setRegs(&orig_regs_);
                setFp(&orig_fp_);
            }
            ptrace(PTRACE_DETACH, tid_, nullptr, nullptr);
            attached_ = false;
        }
        closeFd();
    }
};
std::unique_ptr<KittyMemoryMgr> g_mgr;
pid_t g_attached_pid = 0;
ElfScanner g_il2cpp;
pid_t s_live_pid = 0;
double s_last_status = -10.0;

bool s_esp = true;
bool s_aimbot = false;
float s_max_distance = 200.0f;
float s_fov = 220.0f;

// Customize window state (aim/tracer line).
bool s_show_customize = false;
bool s_block_ss = false;
bool s_draw_aim_line = true;
int s_line_start = 1; // 0 = top, 1 = bottom, 2 = center
float s_line_color[4] = {60.0f / 255.0f, 1.0f, 100.0f / 255.0f, 230.0f / 255.0f};
float s_line_thickness = 1.5f;

std::atomic<bool> g_cfg_esp{true};
std::atomic<bool> g_cfg_aimbot{false};
std::atomic<float> g_cfg_maxdist{200.0f};
std::atomic<float> g_cfg_fov{220.0f};

std::atomic<pid_t> g_scan_pid{0};
std::atomic<uintptr_t> g_scan_base{0};
std::atomic<uint64_t> g_scan_gen{0};
std::mutex g_snapshot_mutex;
Snapshot g_snapshot;

std::string readSmallFile(const std::string &path) {
    std::string out;
    FILE *file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return out;
    }
    char buffer[512];
    size_t size = std::fread(buffer, 1, sizeof(buffer), file);
    std::fclose(file);
    out.assign(buffer, size);
    return out;
}

std::string processName(pid_t pid) {
    std::string name = readSmallFile("/proc/" + std::to_string(pid) + "/cmdline");
    size_t nul = name.find('\0');
    if (nul != std::string::npos) {
        name.resize(nul);
    }
    if (!name.empty()) {
        return name;
    }
    name = readSmallFile("/proc/" + std::to_string(pid) + "/comm");
    while (!name.empty() && (name.back() == '\n' || name.back() == '\0')) {
        name.pop_back();
    }
    return name;
}

bool processAlive(pid_t pid) {
    return pid > 0 && access(("/proc/" + std::to_string(pid)).c_str(), F_OK) == 0;
}

pid_t findProcess(const std::string &needle) {
    if (needle.empty()) {
        return 0;
    }
    pid_t exact = 0;
    DIR *dir = opendir("/proc");
    if (!dir) {
        return 0;
    }
    while (dirent *entry = readdir(dir)) {
        if (!std::isdigit(static_cast<unsigned char>(entry->d_name[0]))) {
            continue;
        }
        pid_t pid = static_cast<pid_t>(std::atoi(entry->d_name));
        if (pid == getpid()) {
            continue;
        }
        if (processName(pid) == needle) {
            exact = pid;
            break;
        }
    }
    closedir(dir);
    return exact;
}

class AimTouch {
public:
    ~AimTouch() {
        if (fd_ >= 0) {
            ioctl(fd_, UI_DEV_DESTROY);
            close(fd_);
        }
    }

    bool ensure() {
        if (fd_ >= 0) {
            return true;
        }
        if (failed_) {
            return false;
        }
        detectRange();
        fd_ = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
        if (fd_ < 0) {
            failed_ = true;
            LOGE("aim touch: cannot open /dev/uinput: %s", std::strerror(errno));
            return false;
        }
        ioctl(fd_, UI_SET_EVBIT, EV_SYN);
        ioctl(fd_, UI_SET_EVBIT, EV_ABS);
        ioctl(fd_, UI_SET_EVBIT, EV_KEY);
        ioctl(fd_, UI_SET_ABSBIT, ABS_X);
        ioctl(fd_, UI_SET_ABSBIT, ABS_Y);
        ioctl(fd_, UI_SET_ABSBIT, ABS_MT_POSITION_X);
        ioctl(fd_, UI_SET_ABSBIT, ABS_MT_POSITION_Y);
        ioctl(fd_, UI_SET_ABSBIT, ABS_MT_SLOT);
        ioctl(fd_, UI_SET_ABSBIT, ABS_MT_TRACKING_ID);
        ioctl(fd_, UI_SET_KEYBIT, BTN_TOUCH);
        ioctl(fd_, UI_SET_KEYBIT, BTN_TOOL_FINGER);
        ioctl(fd_, UI_SET_PROPBIT, INPUT_PROP_DIRECT);

        struct uinput_user_dev dev{};
        std::snprintf(dev.name, UINPUT_MAX_NAME_SIZE, "sniper3d-aim-touch");
        dev.id.bustype = BUS_VIRTUAL;
        dev.id.vendor = 0x1209;
        dev.id.product = 0x0003;
        dev.id.version = 1;
        setRanges(dev);
        if (write(fd_, &dev, sizeof(dev)) < 0 || ioctl(fd_, UI_DEV_CREATE) < 0) {
            LOGE("aim touch: create failed: %s", std::strerror(errno));
            close(fd_);
            fd_ = -1;
            failed_ = true;
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        LOGI("aim touch ready: raw %d..%dx%d..%d rotation=%d",
             min_x_, max_x_, min_y_, max_y_, rotation_);
        return true;
    }

    void swipe(float start_x, float start_y, float dx, float dy, int display_w, int display_h) {
        if (fd_ < 0) {
            return;
        }
        int rx0 = 0, ry0 = 0, rx1 = 0, ry1 = 0;
        toRaw(start_x, start_y, display_w, display_h, &rx0, &ry0);
        toRaw(start_x + dx, start_y + dy, display_w, display_h, &rx1, &ry1);
        const int id = nextTracking();
        emit(EV_ABS, ABS_MT_SLOT, 0);
        emit(EV_ABS, ABS_MT_TRACKING_ID, id);
        emit(EV_ABS, ABS_MT_POSITION_X, rx0);
        emit(EV_ABS, ABS_MT_POSITION_Y, ry0);
        emit(EV_ABS, ABS_X, rx0);
        emit(EV_ABS, ABS_Y, ry0);
        emit(EV_KEY, BTN_TOUCH, 1);
        emit(EV_KEY, BTN_TOOL_FINGER, 1);
        sync();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));

        constexpr int kSteps = 8;
        for (int i = 1; i <= kSteps; ++i) {
            const float t = static_cast<float>(i) / kSteps;
            const int rx = static_cast<int>(std::lround(rx0 + (rx1 - rx0) * t));
            const int ry = static_cast<int>(std::lround(ry0 + (ry1 - ry0) * t));
            emit(EV_ABS, ABS_MT_POSITION_X, rx);
            emit(EV_ABS, ABS_MT_POSITION_Y, ry);
            emit(EV_ABS, ABS_X, rx);
            emit(EV_ABS, ABS_Y, ry);
            sync();
            std::this_thread::sleep_for(std::chrono::milliseconds(7));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
        emit(EV_ABS, ABS_MT_TRACKING_ID, -1);
        emit(EV_KEY, BTN_TOUCH, 0);
        emit(EV_KEY, BTN_TOOL_FINGER, 0);
        sync();
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }

private:
    int fd_ = -1;
    bool failed_ = false;
    int min_x_ = 0;
    int max_x_ = 719;
    int min_y_ = 0;
    int max_y_ = 1611;
    int rotation_ = 0;
    int tracking_ = 100;

    static bool hasAbsBit(int fd, int code) {
        uint8_t bits[(ABS_CNT + 7) / 8] = {0};
        if (ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(bits)), bits) < 0) {
            return false;
        }
        return (bits[code / 8] >> (code % 8)) & 1;
    }

    void detectRange() {
        rotation_ = ani::touchRotation();
        for (int i = 0; i < 24; ++i) {
            char path[64];
            std::snprintf(path, sizeof(path), "/dev/input/event%d", i);
            int fd = open(path, O_RDONLY | O_NONBLOCK);
            if (fd < 0) {
                continue;
            }
            bool usable = hasAbsBit(fd, ABS_MT_POSITION_X) && hasAbsBit(fd, ABS_MT_POSITION_Y);
            char name[128] = {0};
            if (usable) {
                ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
                if (std::strstr(name, "imgui") || std::strstr(name, "aim")) {
                    usable = false;
                }
            }
            if (usable) {
                struct input_absinfo xi{};
                struct input_absinfo yi{};
                if (ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &xi) == 0 &&
                    ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &yi) == 0 &&
                    xi.maximum > xi.minimum && yi.maximum > yi.minimum) {
                    min_x_ = xi.minimum;
                    max_x_ = xi.maximum;
                    min_y_ = yi.minimum;
                    max_y_ = yi.maximum;
                    close(fd);
                    if (rotation_ == 0 && !std::getenv("ANI_TOUCH_ROTATION")) {
                        const bool raw_landscape = (max_x_ - min_x_) > (max_y_ - min_y_);
                        const bool screen_landscape =
                            ani::screenWidth() > ani::screenHeight();
                        if (raw_landscape != screen_landscape) {
                            rotation_ = screen_landscape ? 90 : 270;
                        }
                    }
                    return;
                }
            }
            close(fd);
        }
    }

    void setRanges(struct uinput_user_dev &dev) const {
        dev.absmin[ABS_X] = min_x_;
        dev.absmax[ABS_X] = max_x_;
        dev.absmin[ABS_Y] = min_y_;
        dev.absmax[ABS_Y] = max_y_;
        dev.absmin[ABS_MT_POSITION_X] = min_x_;
        dev.absmax[ABS_MT_POSITION_X] = max_x_;
        dev.absmin[ABS_MT_POSITION_Y] = min_y_;
        dev.absmax[ABS_MT_POSITION_Y] = max_y_;
        dev.absmin[ABS_MT_SLOT] = 0;
        dev.absmax[ABS_MT_SLOT] = 9;
        dev.absmin[ABS_MT_TRACKING_ID] = 0;
        dev.absmax[ABS_MT_TRACKING_ID] = 65535;
    }

    void toRaw(float sx, float sy, int display_w, int display_h, int *rx, int *ry) const {
        const float nx = std::clamp(sx / std::max(1, display_w), 0.0f, 1.0f);
        const float ny = std::clamp(sy / std::max(1, display_h), 0.0f, 1.0f);
        float rnx = nx;
        float rny = ny;
        switch (rotation_) {
            case 90:
                rnx = 1.0f - ny;
                rny = nx;
                break;
            case 180:
                rnx = 1.0f - nx;
                rny = 1.0f - ny;
                break;
            case 270:
                rnx = ny;
                rny = 1.0f - nx;
                break;
            default:
                break;
        }
        *rx = static_cast<int>(std::lround(min_x_ + rnx * (max_x_ - min_x_)));
        *ry = static_cast<int>(std::lround(min_y_ + rny * (max_y_ - min_y_)));
    }

    int nextTracking() {
        if (++tracking_ > 60000) {
            tracking_ = 100;
        }
        return tracking_;
    }

    void emit(int type, int code, int value) {
        struct input_event ev{};
        ev.type = static_cast<uint16_t>(type);
        ev.code = static_cast<uint16_t>(code);
        ev.value = value;
        ssize_t unused = write(fd_, &ev, sizeof(ev));
        (void)unused;
    }

    void sync() { emit(EV_SYN, SYN_REPORT, 0); }
};
static bool plausibleWorld(const float p[3]) {
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]) &&
           std::fabs(p[0]) < 100000.0f && std::fabs(p[1]) < 100000.0f &&
           std::fabs(p[2]) < 100000.0f;
}

static bool fetchEnemies(pid_t pid, uintptr_t base, std::vector<Enemy> &out,
                         int &unity_w, int &unity_h) {
    out.clear();
    const int dispW = std::max(1, ani::screenWidth());
    const int dispH = std::max(1, ani::screenHeight());
    unity_w = dispW;
    unity_h = dispH;

    RemoteCaller rc;
    if (!rc.begin(pid, base)) {
        LOGW("remote begin failed pid=%d base=%llx errno=%d", pid, (unsigned long long)base, errno);
        return false;
    }
    struct CallerEnd {
        RemoteCaller &rc;
        ~CallerEnd() { rc.end(); }
    } guard{rc};

    // LevelController.instance through the static class cell.
    const uintptr_t holder = rc.read64(base + kRvaLevelControllerClass);
    const uintptr_t klass = isHeapPtr(holder) ? rc.read64(holder) : 0;
    const uintptr_t statics = isHeapPtr(klass) ? rc.read64(klass + 0xB8) : 0;
    const uintptr_t inst = isHeapPtr(statics) ? rc.read64(statics + 0x10) : 0;
    if (!isHeapPtr(inst)) {
        return true; // menu or mission not loaded yet
    }

    // Unity's Screen matches the physical overlay display on this game.
    // Keeping this local avoids two extra remote calls every refresh.
    unity_w = dispW;
    unity_h = dispH;

    uint64_t cam64 = 0;
    const int cam_ret = rc.call(kRvaLevelControllerGetCamera, inst, nullptr, 0, &cam64, nullptr);
    if (cam_ret != 0) {
        LOGW("camera call failed ret=%d inst=%#llx holder=%#llx klass=%#llx statics=%#llx erase=%d",
             cam_ret, (unsigned long long)inst, (unsigned long long)holder,
             (unsigned long long)klass, (unsigned long long)statics, errno);
        return false;
    }
    const uintptr_t cam = static_cast<uintptr_t>(cam64);
    if (!isHeapPtr(cam)) {
        return true;
    }

    const uintptr_t list = rc.read64(inst + 0x188); // _personList
    if (!isHeapPtr(list)) {
        return true;
    }
    const uintptr_t items = rc.read64(list + 0x10); // List<T>._items
    const int size = static_cast<int>(rc.read32(list + 0x18)); // List<T>._size
    if (!isHeapPtr(items) || size <= 0 || size > 64) {
        return true;
    }

    const float scale_x = static_cast<float>(dispW) / static_cast<float>(unity_w);
    const float scale_y = static_cast<float>(dispH) / static_cast<float>(unity_h);
    bool call_failed = false;

    for (int i = 0; i < size; ++i) {
        const uintptr_t person = rc.read64(items + 0x20 + static_cast<uintptr_t>(i) * 8);
        if (!isHeapPtr(person) || !rc.read8(person + 0x1B8)) { // _alive
            continue;
        }
        const uintptr_t model = rc.read64(person + 0x178); // _model
        if (!isHeapPtr(model)) {
            continue;
        }
        const uintptr_t head_t = rc.read64(model + 0x20); // PersonModel._head
        const uintptr_t body_t = rc.read64(model + 0x28); // PersonModel._body
        if (!isHeapPtr(head_t) || !isHeapPtr(body_t)) {
            continue;
        }
        float hw[3] = {};
        float bw[3] = {};
        if (rc.call(kRvaTransformGetPosition, head_t, nullptr, 0, nullptr, hw) != 0 ||
            rc.call(kRvaTransformGetPosition, body_t, nullptr, 0, nullptr, bw) != 0) {
            call_failed = true;
            break;
        }
        if (!plausibleWorld(hw) || !plausibleWorld(bw)) {
            continue;
        }
        float hs[3] = {};
        float bs[3] = {};
        if (rc.call(kRvaWorldToScreenPoint, cam, hw, 3, nullptr, hs) != 0 ||
            rc.call(kRvaWorldToScreenPoint, cam, bw, 3, nullptr, bs) != 0) {
            call_failed = true;
            break;
        }
        if (!std::isfinite(hs[0]) || !std::isfinite(hs[1]) || !std::isfinite(hs[2]) ||
            !std::isfinite(bs[0]) || !std::isfinite(bs[1]) || !std::isfinite(bs[2])) {
            continue;
        }
        if (hs[2] <= 0.3f || bs[2] <= 0.3f) {
            continue; // behind the camera
        }
        const float head_x = hs[0] * scale_x;
        const float head_y = (static_cast<float>(unity_h) - hs[1]) * scale_y;
        const float body_x = bs[0] * scale_x;
        const float body_y = (static_cast<float>(unity_h) - bs[1]) * scale_y;
        if (head_x < -60.0f || head_x > dispW + 60.0f ||
            head_y < -60.0f || head_y > dispH + 60.0f) {
            continue;
        }
        float torso = body_y - head_y;
        if (!(torso > 1.0f)) {
            torso = 2.0f;
        }
        Enemy e;
        e.person = person;
        e.head_x = head_x;
        e.head_y = head_y;
        e.body_x = body_x;
        e.body_y = body_y;
        e.feet_y = body_y + torso * 2.6f;
        e.distance = hs[2];
        out.push_back(e);
    }
    if (call_failed) {
        LOGW("enemy loop call failed errno=%d", errno);
    }
    return !call_failed;
}

static const Enemy *pickAimTarget(const std::vector<Enemy> &targets, float fov,
                                 float max_distance, float cx, float cy) {
    const Enemy *best = nullptr;
    float best_dist = fov;
    for (const Enemy &e : targets) {
        if (e.distance > max_distance) {
            continue;
        }
        const float dx = e.head_x - cx;
        const float dy = e.head_y - cy;
        const float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= best_dist) {
            best_dist = dist;
            best = &e;
        }
    }
    return best;
}

struct AimTracker {
    bool pending = false;
    uint64_t gen = 0;
    pid_t pid = 0;
    uintptr_t person = 0;
    float prev_x = 0.0f;
    float prev_y = 0.0f;
    float swipe_x = 0.0f;
    float swipe_y = 0.0f;
    float gain_x = 0.30f;
    float gain_y = 0.36f;
};

static void runAimbot(const std::vector<Enemy> &targets, int dispW, int dispH,
                      float fov, float max_distance, uint64_t gen, pid_t pid,
                      AimTracker &tracker, AimTouch &touch) {
    const float cx = static_cast<float>(dispW) * 0.5f;
    const float cy = static_cast<float>(dispH) * 0.5f;

    if (tracker.pending) {
        if (tracker.gen == gen && tracker.pid == pid) {
            const Enemy *same = nullptr;
            for (const Enemy &e : targets) {
                if (e.person == tracker.person) {
                    same = &e;
                    break;
                }
            }
            if (same) {
                if (std::fabs(tracker.swipe_x) > 6.0f) {
                    const float obs = -(same->head_x - tracker.prev_x) / tracker.swipe_x;
                    if (obs > 0.35f && obs < 12.0f) {
                        const float want = 1.0f / obs;
                        tracker.gain_x = std::clamp(tracker.gain_x + (want - tracker.gain_x) * 0.35f,
                                                    0.12f, 0.80f);
                    }
                }
                if (std::fabs(tracker.swipe_y) > 6.0f) {
                    const float obs = -(same->head_y - tracker.prev_y) / tracker.swipe_y;
                    if (obs > 0.35f && obs < 12.0f) {
                        const float want = 1.0f / obs;
                        tracker.gain_y = std::clamp(tracker.gain_y + (want - tracker.gain_y) * 0.35f,
                                                    0.12f, 0.80f);
                    }
                }
            }
        }
        tracker.pending = false;
    }

    const Enemy *best = pickAimTarget(targets, fov, max_distance, cx, cy);
    if (!best) {
        return;
    }
    const float ex = best->head_x - cx;
    const float ey = best->head_y - cy;
    if (std::sqrt(ex * ex + ey * ey) <= 6.0f) {
        return;
    }
    const float dx = std::clamp(ex * tracker.gain_x, -240.0f, 240.0f);
    const float dy = std::clamp(ey * tracker.gain_y, -240.0f, 240.0f);
    if (std::fabs(dx) <= 1.5f && std::fabs(dy) <= 1.5f) {
        return;
    }
    if (!touch.ensure()) {
        return;
    }
    touch.swipe(cx - dx * 0.5f, cy - dy * 0.5f, dx, dy, dispW, dispH);
    tracker.pending = true;
    tracker.gen = gen;
    tracker.pid = pid;
    tracker.person = best->person;
    tracker.prev_x = best->head_x;
    tracker.prev_y = best->head_y;
    tracker.swipe_x = dx;
    tracker.swipe_y = dy;
}

std::atomic<bool> g_worker_stop{false};

static void workerLoop() {
    AimTouch touch;
    AimTracker tracker;
    bool published = false;
    int fail_count = 0;

    while (!g_worker_stop.load()) {
        const pid_t pid = g_scan_pid.load();
        const uintptr_t base = g_scan_base.load();
        const bool want_esp = g_cfg_esp.load();
        const bool want_aim = g_cfg_aimbot.load();
        if (pid <= 0 || base == 0 || (!want_esp && !want_aim) || !processAlive(pid)) {
            tracker.pending = false;
            fail_count = 0;
            if (published) {
                std::lock_guard<std::mutex> lock(g_snapshot_mutex);
                g_snapshot = Snapshot{};
                published = false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        const uint64_t gen = g_scan_gen.load();
        const auto started = std::chrono::steady_clock::now();
        std::vector<Enemy> targets;
        int uw = 0;
        int uh = 0;
        const bool ok = fetchEnemies(pid, base, targets, uw, uh);
        if (!ok) {
            fail_count++;
            if (fail_count == 3) {
                LOGW("enemy scan failed for pid %d", pid);
            }
            if (fail_count >= 3 && g_scan_gen.load() == gen) {
                std::lock_guard<std::mutex> lock(g_snapshot_mutex);
                g_snapshot = Snapshot{};
                published = false;
            }
        } else {
            fail_count = 0;
            if (g_scan_gen.load() == gen && g_scan_pid.load() == pid) {
                const int dispW = std::max(1, ani::screenWidth());
                const int dispH = std::max(1, ani::screenHeight());
                if (g_cfg_aimbot.load()) {
                    runAimbot(targets, dispW, dispH, g_cfg_fov.load(),
                              g_cfg_maxdist.load(), gen, pid, tracker, touch);
                } else {
                    tracker.pending = false;
                }
                {
                    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
                    g_snapshot.enemies = targets;
                    g_snapshot.valid = true;
                }
                published = true;
            }
        }

        const int interval_ms = want_aim ? 105 : 160;
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - started)
                                 .count();
        const long sleep_ms = static_cast<long>(interval_ms) - static_cast<long>(elapsed);
        if (sleep_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
        } else {
            std::this_thread::yield();
        }
    }
}

static std::thread g_worker_thread;

static void startWorker() {
    if (!g_worker_thread.joinable()) {
        g_worker_stop.store(false);
        g_worker_thread = std::thread(workerLoop);
    }
}

static void stopWorker() {
    g_worker_stop.store(true);
    if (g_worker_thread.joinable()) {
        g_worker_thread.join();
    }
}
void clearSnapshot() {
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = Snapshot{};
}

void detachProcess(bool announce = true) {
    g_scan_gen.fetch_add(1);
    g_scan_pid.store(0);
    g_scan_base.store(0);
    clearSnapshot();
    g_mgr.reset();
    g_attached_pid = 0;
    g_il2cpp = ElfScanner{};
    if (announce) {
        notify("Detached", 1);
    }
}

bool attachProcess(pid_t pid) {
    if (pid <= 0) {
        return false;
    }
    auto mgr = std::make_unique<KittyMemoryMgr>();
    if (!mgr->initialize(pid, EK_MEM_OP_SYSCALL, true) || !mgr->isMemValid()) {
        notify("Attach failed (root required)", 2);
        return false;
    }
    ElfScanner elf = mgr->elfScanner.findElf("libil2cpp.so");
    if (!elf.isValid()) {
        notify("libil2cpp.so not found", 2);
        return false;
    }
    g_mgr = std::move(mgr);
    g_attached_pid = pid;
    g_il2cpp = elf;
    clearSnapshot();
    g_cfg_esp.store(s_esp);
    g_cfg_aimbot.store(s_aimbot);
    g_cfg_maxdist.store(s_max_distance);
    g_cfg_fov.store(s_fov);
    g_scan_base.store(g_il2cpp.base());
    g_scan_gen.fetch_add(1);
    g_scan_pid.store(pid);
    notify("Attached to game", 0);
    return true;
}

void updateLive() {
    if (g_mgr) {
        if (!processAlive(g_attached_pid)) {
            detachProcess(false);
            notify("Game closed", 2);
        }
        return;
    }
    s_live_pid = findProcess(kDefaultPackage);
}

void drawOverlay() {
    const float dispW = static_cast<float>(std::max(1, ani::screenWidth()));
    const float dispH = static_cast<float>(std::max(1, ani::screenHeight()));
    Snapshot snap;
    {
        std::lock_guard<std::mutex> lock(g_snapshot_mutex);
        snap.enemies = g_snapshot.enemies;
        snap.valid = g_snapshot.valid;
    }
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    const ImVec2 center(dispW * 0.5f, dispH * 0.5f);

    if (s_esp) {
        for (const Enemy &e : snap.enemies) {
            if (e.distance > s_max_distance) {
                continue;
            }
            const float box_h = std::max(8.0f, e.feet_y - e.head_y);
            const float half_w = std::clamp(box_h * 0.20f, 8.0f, 120.0f);
            const float cx = (e.head_x + e.body_x) * 0.5f;
            if (s_draw_aim_line) {
                const ImVec2 line_start =
                    s_line_start == 0 ? ImVec2(center.x, 20.0f)
                    : s_line_start == 2 ? center
                                        : ImVec2(center.x, dispH - 20.0f);
                const ImU32 line_col = ImGui::ColorConvertFloat4ToU32(
                    ImVec4(s_line_color[0], s_line_color[1], s_line_color[2], s_line_color[3]));
                draw->AddLine(line_start, ImVec2(cx, e.feet_y), line_col, s_line_thickness);
            }
            draw->AddRect(ImVec2(cx - half_w, e.head_y), ImVec2(cx + half_w, e.feet_y),
                          IM_COL32(255, 255, 255, 235), 2.0f, 0, 1.8f);
            char text[32];
            std::snprintf(text, sizeof(text), "%.0fm", e.distance);
            const ImVec2 ts = ImGui::CalcTextSize(text);
            draw->AddText(ImVec2(cx - ts.x * 0.5f, e.head_y - ts.y - 3.0f),
                          IM_COL32(255, 215, 60, 255), text);
        }
    }

    if (s_aimbot) {
        draw->AddCircle(center, s_fov, IM_COL32(255, 140, 25, 220), 72, 1.5f);
        const Enemy *best = pickAimTarget(snap.enemies, s_fov, s_max_distance,
                                          center.x, center.y);
        if (best) {
            const ImVec2 p(best->head_x, best->head_y);
            draw->AddCircle(p, 9.0f, IM_COL32(255, 50, 50, 255), 24, 2.2f);
            draw->AddLine(center, p, IM_COL32(255, 50, 50, 200), 1.8f);
        }
        draw->AddCircle(center, 4.0f, IM_COL32(255, 255, 255, 220), 16, 1.2f);
        draw->AddLine(ImVec2(center.x - 10.0f, center.y), ImVec2(center.x + 10.0f, center.y),
                      IM_COL32(255, 255, 255, 220), 1.0f);
        draw->AddLine(ImVec2(center.x, center.y - 10.0f), ImVec2(center.x, center.y + 10.0f),
                      IM_COL32(255, 255, 255, 220), 1.0f);
    }
}

} // namespace

void ui_main() {
    startWorker();
    g_cfg_esp.store(s_esp);
    g_cfg_aimbot.store(s_aimbot);
    g_cfg_maxdist.store(s_max_distance);
    g_cfg_fov.store(s_fov);

    const double now = ImGui::GetTime();
    if (now - s_last_status > 1.0) {
        updateLive();
        s_last_status = now;
    }

    ImGui::SetNextWindowPos(ImVec2(24.0f, 24.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Sniper 3D", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    if (g_mgr) {
        ImGui::TextColored(ImVec4(0.25f, 1.0f, 0.35f, 1.0f), "Attached");
        ImGui::SameLine();
        ImGui::TextDisabled("PID %d", g_attached_pid);
    } else if (s_live_pid > 0) {
        ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.25f, 1.0f), "Game found");
        ImGui::SameLine();
        ImGui::TextDisabled("PID %d - not attached", s_live_pid);
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f), "Open Sniper 3D first");
    }

    ImGui::Spacing();
    if (g_mgr) {
        if (ImGui::Button("Detach", ImVec2(180.0f, 38.0f))) {
            detachProcess();
        }
    } else {
        ImGui::BeginDisabled(s_live_pid <= 0);
        if (ImGui::Button("Attach to Sniper 3D", ImVec2(240.0f, 38.0f))) {
            attachProcess(s_live_pid);
        }
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(90.0f, 38.0f))) {
        stopWorker();
        detachProcess(false);
        ani::requestExit();
    }

    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Toggle("ESP - show enemies", &s_esp);
    ImGui::TextDisabled("Boxes, lines and distance for real enemies.");
    ImGui::Spacing();
    ImGui::Toggle("Aimbot - auto aim", &s_aimbot);
    ImGui::TextDisabled("Moves your aim to the nearest enemy in the circle.");
    ImGui::Spacing();

    if (s_esp) {
        ImGui::SetNextItemWidth(260.0f);
        ImGui::SliderFloat("Max distance", &s_max_distance, 10.0f, 300.0f, "%.0f m");
        if (ImGui::Button("Customize", ImVec2(130.0f, 32.0f))) {
            s_show_customize = !s_show_customize;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Aim line style");
    }
    if (s_aimbot) {
        ImGui::SetNextItemWidth(260.0f);
        ImGui::SliderFloat("Aim range", &s_fov, 40.0f, 500.0f, "%.0f px");
    }

    ImGui::Spacing();
    if (ImGui::Toggle("Block screenshot", &s_block_ss)) {
        blockSS(s_block_ss);
        notify(s_block_ss ? "Screenshot blocking on" : "Screenshot blocking off", 0);
    }
    ImGui::TextDisabled("Hides the overlay from screenshots and recording.");

    ImGui::Separator();
    if (g_mgr) {
        size_t count = 0;
        bool valid = false;
        {
            std::lock_guard<std::mutex> lock(g_snapshot_mutex);
            count = g_snapshot.enemies.size();
            valid = g_snapshot.valid;
        }
        if (valid) {
            ImGui::Text("Enemies detected: %zu", count);
        } else {
            ImGui::TextDisabled("Waiting for mission data...");
        }
    } else {
        ImGui::TextDisabled("Attach after entering a mission.");
    }
    ImGui::TextDisabled("For offline / educational use only.");
    ImGui::Separator();
    ImGui::TextDisabled("Made by Mahadi Bin Iqbal");
    ImGui::TextDisabled("islammdmahadi943@gmail.com");
    ImGui::TextDisabled("Part of the android-native-imgui project");
    ImGui::End();

    if (s_show_customize) {
        ImGui::SetNextWindowPos(ImVec2(450.0f, 24.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Customize aim line", &s_show_customize,
                     ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Checkbox("Show aim line", &s_draw_aim_line);
        ImGui::Spacing();
        ImGui::Text("Line start");
        ImGui::RadioButton("Top", &s_line_start, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Bottom", &s_line_start, 1);
        ImGui::SameLine();
        ImGui::RadioButton("Center", &s_line_start, 2);
        ImGui::Spacing();
        ImGui::SetNextItemWidth(240.0f);
        ImGui::SliderFloat("Thickness", &s_line_thickness, 0.5f, 5.0f, "%.1f");
        ImGui::ColorEdit4("Line color", s_line_color, ImGuiColorEditFlags_NoInputs);
        ImGui::Spacing();
        if (ImGui::Button("Reset", ImVec2(100.0f, 30.0f))) {
            s_draw_aim_line = true;
            s_line_start = 1;
            s_line_color[0] = 60.0f / 255.0f;
            s_line_color[1] = 1.0f;
            s_line_color[2] = 100.0f / 255.0f;
            s_line_color[3] = 230.0f / 255.0f;
            s_line_thickness = 1.5f;
        }
        ImGui::SameLine();
        if (ImGui::Button("Close", ImVec2(100.0f, 30.0f))) {
            s_show_customize = false;
        }
        ImGui::Separator();
        ImGui::TextDisabled("Made by Mahadi Bin Iqbal");
        ImGui::TextDisabled("Part of the android-native-imgui project");
        ImGui::End();
    }

    drawOverlay();
}
