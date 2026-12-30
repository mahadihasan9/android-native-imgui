/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 *
 * Real ESP / aimbot example for an offline Unity IL2CPP game (Sniper 3D).
 *
 * How it works:
 *   1. Find the game process with KittyMemoryEx::getProcessID().
 *   2. Initialize a KittyMemoryMgr (external, EK_MEM_OP_SYSCALL, no injection),
 *      resolve libil2cpp.so with elfScanner.findElf(), and read the game's
 *      fields directly with mgr.readMem().
 *   3. KittyMemoryEx's trace manager briefly attaches to the game's main
 *      thread and calls Transform.get_position / Camera.WorldToScreenPoint
 *      with callFunctionSimd() (float Vector3 arguments/returns). It restores
 *      every register and detaches, leaving nothing in the game.
 *   4. Real enemy positions are projected to the overlay for ESP. While
 *      aimbot is enabled, built-in ani::swipe() moves the player's aim toward
 *      the nearest enemy through a virtual touch device.
 *      Touch rotation follows the display rotation automatically (override
 *      with ANI_TOUCH_ROTATION only if a device needs it).
 *
 * Target-specific offsets below match the dumped arm64 libil2cpp.so used for
 * this example. They are not universal across game versions.
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "ani/async.h"
#include "ani/log.h"
#include "ani/memory.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/toggle.h"

namespace {

constexpr const char *kDefaultPackage = "com.fungames.sniper3d";

// Offsets / RVAs for the target build of libil2cpp.so (arm64-v8a).
constexpr uintptr_t kRvaLevelControllerClass = 0x8345AD0;
constexpr uintptr_t kRvaLevelControllerGetCamera = 0x3AE2D74;
constexpr uintptr_t kRvaWorldToScreenPoint = 0x75393F0;
constexpr uintptr_t kRvaTransformGetPosition = 0x7599074;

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

struct AttachResult {
    std::unique_ptr<KittyMemoryMgr> mgr;
    ElfScanner elf;
    pid_t pid = 0;
    const char *error = nullptr;
};

static bool isPlausibleUserPtr(uintptr_t v) {
    return v >= 0x10000ULL && v < 0x1000000000000ULL;
}

// Android changes where the linker and allocators place mappings between
// releases (on Android 17 libil2cpp metadata and game heaps sit below
// 0x7000000000). Probe the target process instead of assuming a fixed range.
static bool isMappedPtr(KittyMemoryMgr &mgr, uintptr_t v) {
    uint64_t probe = 0;
    return isPlausibleUserPtr(v) &&
           mgr.readMem(v, &probe, sizeof(probe)) == sizeof(probe);
}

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

static bool plausibleWorld(const float p[3]) {
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]) &&
           std::fabs(p[0]) < 100000.0f && std::fabs(p[1]) < 100000.0f &&
           std::fabs(p[2]) < 100000.0f;
}

static bool fetchEnemies(KittyMemoryMgr &mgr, uintptr_t base, std::vector<Enemy> &out,
                         int &unity_w, int &unity_h) {
    out.clear();
    const int dispW = std::max(1, ani::screenWidth());
    const int dispH = std::max(1, ani::screenHeight());
    unity_w = dispW;
    unity_h = dispH;

    // KittyMemoryEx trace manager: attach to the main thread for a few remote
    // calls, then always detach when this function returns.
    if (!mgr.trace.attach()) {
        ani::LOGW("trace attach failed base=%#llx", (unsigned long long)base);
        return false;
    }
    struct TraceDetach {
        KittyTraceMgr &trace;
        ~TraceDetach() { trace.detach(); }
    } trace_guard{mgr.trace};

    // LevelController.instance through the static class cell.
    uintptr_t holder = 0;
    mgr.readMem(base + kRvaLevelControllerClass, &holder, sizeof(holder));
    uintptr_t klass = 0;
    if (isMappedPtr(mgr, holder)) {
        mgr.readMem(holder, &klass, sizeof(klass));
    }
    uintptr_t statics = 0;
    if (isMappedPtr(mgr, klass)) {
        mgr.readMem(klass + 0xB8, &statics, sizeof(statics));
    }
    uintptr_t inst = 0;
    if (isMappedPtr(mgr, statics)) {
        mgr.readMem(statics + 0x10, &inst, sizeof(inst));
    }
    if (!isMappedPtr(mgr, inst)) {
        return true; // menu or mission not loaded yet
    }

    // KittyMemoryEx leaves unused argument registers untouched, so pass
    // explicit 0s where the original function call had zeroed x1/x2.
    kitty_rp_call_t camera =
        mgr.trace.callFunction(base + kRvaLevelControllerGetCamera, inst, 0, 0);
    if (camera.status != KT_RP_CALL_SUCCESS) {
        ani::LOGW("camera call failed status=%d", static_cast<int>(camera.status));
        return false;
    }
    const uintptr_t cam = camera.result.ptr;
    if (!isMappedPtr(mgr, cam)) {
        return true;
    }

    uintptr_t list = 0;
    mgr.readMem(inst + 0x188, &list, sizeof(list)); // _personList
    if (!isMappedPtr(mgr, list)) {
        return true;
    }
    uintptr_t items = 0;
    mgr.readMem(list + 0x10, &items, sizeof(items)); // List<T>._items
    int32_t size32 = 0;
    mgr.readMem(list + 0x18, &size32, sizeof(size32)); // List<T>._size
    const int size = static_cast<int>(size32);
    if (!isMappedPtr(mgr, items) || size <= 0 || size > 64) {
        return true;
    }

    const float scale_x = static_cast<float>(dispW) / static_cast<float>(unity_w);
    const float scale_y = static_cast<float>(dispH) / static_cast<float>(unity_h);
    bool call_failed = false;

    for (int i = 0; i < size; ++i) {
        uintptr_t person = 0;
        mgr.readMem(items + 0x20 + static_cast<uintptr_t>(i) * 8, &person, sizeof(person));
        if (!isMappedPtr(mgr, person)) {
            continue;
        }
        uint8_t alive = 0;
        mgr.readMem(person + 0x1B8, &alive, sizeof(alive)); // _alive
        if (!alive) {
            continue;
        }
        uintptr_t model = 0;
        mgr.readMem(person + 0x178, &model, sizeof(model)); // _model
        if (!isMappedPtr(mgr, model)) {
            continue;
        }
        uintptr_t head_t = 0;
        uintptr_t body_t = 0;
        mgr.readMem(model + 0x20, &head_t, sizeof(head_t)); // PersonModel._head
        mgr.readMem(model + 0x28, &body_t, sizeof(body_t)); // PersonModel._body
        if (!isMappedPtr(mgr, head_t) || !isMappedPtr(mgr, body_t)) {
            continue;
        }

        // Transform.get_position(Transform* __this) returns a Vector3 (3 floats).
        float hw[3] = {};
        float bw[3] = {};
        kitty_rp_call_t head_pos = mgr.trace.callFunctionSimd(
            base + kRvaTransformGetPosition, nullptr, 0, hw, 3, head_t, 0, 0);
        kitty_rp_call_t body_pos = mgr.trace.callFunctionSimd(
            base + kRvaTransformGetPosition, nullptr, 0, bw, 3, body_t, 0, 0);
        if (head_pos.status != KT_RP_CALL_SUCCESS || body_pos.status != KT_RP_CALL_SUCCESS) {
            call_failed = true;
            break;
        }
        if (!plausibleWorld(hw) || !plausibleWorld(bw)) {
            continue;
        }

        // WorldToScreenPoint(Camera* __this, Vector3 world, MethodInfo* method)
        // takes the floats in SIMD registers and returns a Vector3 in SIMD regs.
        float hs[3] = {};
        float bs[3] = {};
        kitty_rp_call_t head_screen = mgr.trace.callFunctionSimd(
            base + kRvaWorldToScreenPoint, hw, 3, hs, 3, cam, 0, 0);
        kitty_rp_call_t body_screen = mgr.trace.callFunctionSimd(
            base + kRvaWorldToScreenPoint, bw, 3, bs, 3, cam, 0, 0);
        if (head_screen.status != KT_RP_CALL_SUCCESS ||
            body_screen.status != KT_RP_CALL_SUCCESS) {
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
        ani::LOGW("enemy loop remote call failed");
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
                      AimTracker &tracker) {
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
    const float start_x = cx - dx * 0.5f;
    const float start_y = cy - dy * 0.5f;
    if (!ani::swipe(start_x, start_y, start_x + dx, start_y + dy)) {
        return;
    }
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
static std::thread g_worker_thread;
static ani::async::Task<AttachResult> g_attach_task;
static ani::async::Task<void> g_detach_task;
static ani::async::Task<pid_t> g_probe_task;
static bool g_detaching = false;
static bool g_detach_announce = false;
static bool g_detach_game_closed = false;

static bool isGameForeground(pid_t pid) {
    char path[64];
    std::snprintf(path, sizeof(path), "/proc/%d/oom_score_adj", static_cast<int>(pid));
    FILE *f = std::fopen(path, "r");
    if (!f) {
        return false;
    }
    int adj = 0;
    const bool ok = std::fscanf(f, "%d", &adj) == 1;
    std::fclose(f);
    return ok && adj <= 0;
}

static void workerLoop() {
    AimTracker tracker;
    bool published = false;
    int fail_count = 0;

    while (!g_worker_stop.load()) {
        const pid_t pid = g_scan_pid.load();
        const uintptr_t base = g_scan_base.load();
        KittyMemoryMgr *mgr = g_mgr.get();
        const bool want_esp = g_cfg_esp.load();
        const bool want_aim = g_cfg_aimbot.load();
        if (pid <= 0 || base == 0 || !mgr || (!want_esp && !want_aim) ||
            !mgr->trace.isAlive() || !isGameForeground(pid)) {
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
        const bool ok = fetchEnemies(*mgr, base, targets, uw, uh);
        if (!ok) {
            fail_count++;
            if (fail_count == 3) {
                ani::LOGW("enemy scan failed for pid %d", pid);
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
                              g_cfg_maxdist.load(), gen, pid, tracker);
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

static void startWorker() {
    if (!g_worker_thread.joinable()) {
        g_worker_stop.store(false);
        g_worker_thread = std::thread(workerLoop);
    }
}

static AttachResult performAttach(pid_t pid) {
    AttachResult result;
    if (pid <= 0) {
        result.error = "Attach failed (root required)";
        return result;
    }
    auto mgr = std::make_unique<KittyMemoryMgr>();
    if (!mgr->initialize(pid, EK_MEM_OP_SYSCALL, true) || !mgr->isMemValid()) {
        result.error = "Attach failed (root required)";
        return result;
    }
    mgr->trace.setRemoteCallTimeout(1500);
    ElfScanner elf = mgr->elfScanner.findElf("libil2cpp.so");
    if (!elf.isValid()) {
        result.error = "libil2cpp.so not found";
        return result;
    }
    result.mgr = std::move(mgr);
    result.elf = elf;
    result.pid = pid;
    return result;
}

static void startAttach(pid_t pid) {
    if (g_attach_task.valid() || g_detaching || g_mgr) return;
    g_attach_task = ani::async::run([pid]() {
        return performAttach(pid);
    });
}

static void detachProcess(bool announce = true, bool gameClosed = false) {
    if (g_detaching) return;
    g_detaching = true;
    g_detach_announce = announce;
    g_detach_game_closed = gameClosed;
    g_worker_stop.store(true);
    g_detach_task = ani::async::run([]() {
        if (g_worker_thread.joinable()) g_worker_thread.join();
    });
}

void clearSnapshot() {
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = Snapshot{};
}

static void finishAttach() {
    AttachResult result;
    const bool ok = g_attach_task.take(result);
    g_attach_task.reset();
    if (!ok || result.error || !result.mgr) {
        ani::notify(result.error ? result.error : "Attach failed (root required)", NotifyType::Error);
        return;
    }
    g_mgr = std::move(result.mgr);
    g_attached_pid = result.pid;
    g_il2cpp = result.elf;
    clearSnapshot();
    g_cfg_esp.store(s_esp);
    g_cfg_aimbot.store(s_aimbot);
    g_cfg_maxdist.store(s_max_distance);
    g_cfg_fov.store(s_fov);
    g_scan_base.store(g_il2cpp.base());
    g_scan_gen.fetch_add(1);
    g_scan_pid.store(result.pid);
    g_detaching = false;
    g_probe_task.reset();
    startWorker();
    ani::notify("Attached to game", NotifyType::Success);
}

static void finishDetach() {
    g_detach_task.take();
    g_detach_task.reset();
    g_detaching = false;
    g_scan_gen.fetch_add(1);
    g_scan_pid.store(0);
    g_scan_base.store(0);
    clearSnapshot();
    g_mgr.reset();
    g_attached_pid = 0;
    g_il2cpp = ElfScanner{};
    g_probe_task.reset();
    if (g_detach_game_closed) ani::notify("Game closed", NotifyType::Error);
    else if (g_detach_announce) ani::notify("Detached", NotifyType::Warning);
}

static void pollAsync() {
    if (g_attach_task.valid() && g_attach_task.ready()) {
        finishAttach();
    }
    if (g_detach_task.valid() && g_detach_task.ready()) {
        finishDetach();
    }
    if (g_probe_task.valid() && g_probe_task.ready()) {
        pid_t pid = 0;
        if (g_probe_task.take(pid)) {
            s_live_pid = pid;
        }
        g_probe_task.reset();
    }
}

void updateLive() {
    if (g_detaching) return;
    if (g_mgr) {
        if (!g_mgr->trace.isAlive()) {
            detachProcess(false, true);
        }
        return;
    }
    if (!g_probe_task.valid()) {
        g_probe_task = ani::async::run([]() {
            return KittyMemoryEx::getProcessID(kDefaultPackage);
        });
    }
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
    pollAsync();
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
        ImGui::BeginDisabled(g_detaching);
        if (ImGui::Button(g_detaching ? "Detaching..." : "Detach", ImVec2(180.0f, 38.0f))) {
            detachProcess();
        }
        ImGui::EndDisabled();
    } else {
        const bool attaching = g_attach_task.valid();
        ImGui::BeginDisabled(s_live_pid <= 0 || attaching || g_detaching);
        if (ImGui::Button(attaching ? "Attaching..." : "Attach to Sniper 3D",
                          ImVec2(240.0f, 38.0f))) {
            startAttach(s_live_pid);
        }
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("Exit", ImVec2(90.0f, 38.0f))) {
        g_worker_stop.store(true);
        if (g_detach_task.valid()) {
            if (!g_detach_task.ready()) g_detach_task.wait();
            g_detach_task.take();
            g_detach_task.reset();
        }
        if (g_worker_thread.joinable()) g_worker_thread.join();
        g_detaching = false;
        ani::requestExit();
    }

    ImGui::Separator();
    ImGui::Spacing();
    ani::ui::toggle("ESP - show enemies", &s_esp);
    ImGui::TextDisabled("Boxes, lines and distance for real enemies.");
    ImGui::Spacing();
    ani::ui::toggle("Aimbot - auto aim", &s_aimbot);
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
    if (ani::ui::toggle("Block screenshot", &s_block_ss)) {
        ani::blockSS(s_block_ss);
        ani::notify(s_block_ss ? "Screenshot blocking on" : "Screenshot blocking off", NotifyType::Success);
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
