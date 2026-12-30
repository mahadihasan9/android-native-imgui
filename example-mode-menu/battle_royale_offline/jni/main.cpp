/*
 * Copyright (c) 2026 Mahadi Bin Iqbal
 * islammdmahadi943@gmail.com
 * MIT License
 *
 * Clean 2D ESP + aimbot menu for the offline Unity IL2CPP game SWAT Fire
 * Battleground (in-game title: Battle Royale League, package
 * com.offlinexgames.SwatFireBattleground).
 *
 * How it works:
 *   1. KittyMemoryMgr attaches to the running game from our root overlay
 *      (external process, EK_MEM_OP_SYSCALL, no injection).
 *   2. unityscan::Scanner resolves the NPCRegistry class by name and scans the
 *      live NPCRegistry object. Its Npcs list (List<AI>) is the real enemy list.
 *   3. AI fields (spawned, faction, HP, transform, eye height) are read with
 *      KittyMemory / unityscan. Enemy world positions are projected with
 *      Transform.get_position and Camera.WorldToScreenPoint, called briefly via
 *      KittyTraceMgr (registers restored, trace detached after every scan).
 *   4. The ImGui overlay draws boxes, HP bars, distance labels and optional
 *      snaplines for the real enemies in the current mission.
 *   5. While aimbot is enabled, built-in ani::swipe() moves the player's aim
 *      toward the nearest enemy inside the aim circle through a virtual touch
 *      device. Touch rotation follows the display rotation automatically.
 *
 * All offsets and RVAs below match the dumped arm64-v8a libil2cpp.so for this
 * game version. If the game updates, refresh the dump and update the constants.
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "ani/async.h"
#include "ani/log.h"
#include "ani/memory.h"
#include "ani/ui.h"
#include "ani/ui/notify.h"
#include "ani/ui/toggle.h"

namespace {

constexpr const char *kGamePackage = "com.offlinexgames.SwatFireBattleground";

// --- Unity object header ----------------------------------------------------
constexpr uintptr_t kOffObjectCachedPtr = 0x10;

// --- Game fields ------------------------------------------------------------
constexpr uintptr_t kOffRegistryNpcs = 0x28;  // List<AI> Npcs

constexpr uintptr_t kOffListItems = 0x10;     // AI[] _items
constexpr uintptr_t kOffListSize = 0x18;      // int _size

constexpr uintptr_t kOffAiSpawned = 0x20;              // bool spawned
constexpr uintptr_t kOffAiCharacterDamage = 0x70;      // CharacterDamage
constexpr uintptr_t kOffAiFaction = 0xF0;              // int factionNum
constexpr uintptr_t kOffAiTransform = 0x100;           // Transform myTransform
constexpr uintptr_t kOffAiEyeHeight = 0x22C;           // float eyeHeight

constexpr uintptr_t kOffCharacterDamageHp = 0x38;      // float hitPoints
constexpr uintptr_t kOffCharacterDamageMaxHp = 0x3C;   // float initialHitPoints

// --- Method RVAs in libil2cpp.so --------------------------------------------
constexpr uintptr_t kRvaTransformGetPosition = 0x1DACDD0;
constexpr uintptr_t kRvaCameraGetMain = 0x1D71BF0;
constexpr uintptr_t kRvaCameraWorldToScreenPoint = 0x1D7194C;
constexpr uintptr_t kRvaScreenGetWidth = 0x1D7A074;
constexpr uintptr_t kRvaScreenGetHeight = 0x1D7A09C;

constexpr int kMaxListSize = 512;
constexpr int kScanIntervalMs = 120;

struct Enemy {
    uintptr_t ai = 0;
    float head_x = 0.0f;
    float head_y = 0.0f;
    float feet_x = 0.0f;
    float feet_y = 0.0f;
    float distance = 0.0f;
    float hp = 0.0f;
    float max_hp = 0.0f;
    int faction = 0;
};

struct Snapshot {
    std::vector<Enemy> enemies;
    bool valid = false;
    int list_size = 0;
    int active = 0;
    int hostile = 0;
    uintptr_t registry = 0;
    uintptr_t camera = 0;
    int unity_w = 0;
    int unity_h = 0;
    int scan_ms = 0;
    std::string status = "not attached";
};

struct AttachResult {
    std::unique_ptr<KittyMemoryMgr> mgr;
    std::unique_ptr<unityscan::Scanner> scanner;
    uintptr_t base = 0;
    pid_t pid = 0;
    const char *error = nullptr;
};

// --- Shared session state ----------------------------------------------------
static std::unique_ptr<KittyMemoryMgr> g_mgr;
static std::unique_ptr<unityscan::Scanner> g_scanner;
static uintptr_t g_il2cpp_base = 0;
static pid_t g_attached_pid = 0;
static pid_t g_live_pid = 0;
static double g_last_poll = -10.0;

static std::atomic<bool> g_cfg_esp{true};
static std::atomic<bool> g_worker_stop{false};
static std::thread g_worker_thread;
static ani::async::Task<AttachResult> g_attach_task;
static ani::async::Task<void> g_detach_task;
static ani::async::Task<pid_t> g_probe_task;
static bool g_detaching = false;
static bool g_detach_announce = false;
static bool g_detach_game_closed = false;
static std::mutex g_snapshot_mutex;
static Snapshot g_snapshot;

// --- Menu state --------------------------------------------------------------
static bool s_esp = true;
static bool s_show_boxes = true;
static bool s_show_health = true;
static bool s_show_distance = true;
static float s_max_distance = 200.0f;

static bool s_show_customize = false;
static bool s_draw_line = true;
static int s_line_start = 1;  // 0 = top, 1 = bottom, 2 = center
static float s_line_color[4] = {60.0f / 255.0f, 1.0f, 100.0f / 255.0f, 230.0f / 255.0f};
static float s_line_thickness = 1.5f;
static bool s_block_ss = false;

// --- Helpers -----------------------------------------------------------------
static bool isGameForeground(pid_t pid) {
    char path[64];
    std::snprintf(path, sizeof(path), "/proc/%d/oom_score_adj", static_cast<int>(pid));
    FILE *file = std::fopen(path, "r");
    if (!file) return false;
    int adj = 0;
    const bool ok = std::fscanf(file, "%d", &adj) == 1;
    std::fclose(file);
    return ok && adj <= 0;
}

static bool plausibleWorld(const float p[3]) {
    return std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]) &&
           std::fabs(p[0]) < 100000.0f && std::fabs(p[1]) < 100000.0f &&
           std::fabs(p[2]) < 100000.0f;
}

static bool finiteVec(const float v[3]) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

static void setSnapshot(const Snapshot &snapshot) {
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot = snapshot;
}

static void setStatus(const std::string &status) {
    std::lock_guard<std::mutex> lock(g_snapshot_mutex);
    g_snapshot.status = status;
}

struct EnemyList {
    uintptr_t list = 0;
    uintptr_t items = 0;
    int size = 0;
};

static bool readEnemyList(unityscan::Scanner &scanner, uintptr_t registry, EnemyList &out) {
    out = EnemyList{};
    if (!registry || !scanner.readableAddr(registry)) return false;
    if (scanner.read<uintptr_t>(registry + kOffObjectCachedPtr, 0) == 0) return false;

    const uintptr_t list = scanner.read<uintptr_t>(registry + kOffRegistryNpcs, 0);
    if (!scanner.readableAddr(list)) return false;

    const uintptr_t items = scanner.read<uintptr_t>(list + kOffListItems, 0);
    const int size = scanner.read<int32_t>(list + kOffListSize, -1);
    if (size < 0 || size > kMaxListSize) return false;
    if (size > 0 && !scanner.readableAddr(items)) return false;

    out.list = list;
    out.items = items;
    out.size = size;
    return true;
}

struct RegistryPick {
    uintptr_t object = 0;
    int score = -1;
};

static RegistryPick findRegistry(unityscan::Scanner &scanner, uintptr_t registryClass) {
    const std::vector<uintptr_t> candidates =
        scanner.findObjects(registryClass, [&](uintptr_t object) {
            EnemyList list;
            return readEnemyList(scanner, object, list);
        });

    RegistryPick best;
    for (uintptr_t object : candidates) {
        EnemyList list;
        if (!readEnemyList(scanner, object, list)) continue;
        int score = 0;
        if (list.size > 0) {
            const std::vector<uintptr_t> aiPointers = scanner.readArray<uintptr_t>(list.items);
            const int count = std::min(list.size, static_cast<int>(aiPointers.size()));
            for (int i = 0; i < count; ++i) {
                const uintptr_t ai = aiPointers[static_cast<size_t>(i)];
                if (!scanner.readableAddr(ai)) continue;
                if (scanner.read<uintptr_t>(ai + kOffObjectCachedPtr, 0) == 0) continue;
                ++score;
            }
        }
        if (score > best.score) {
            best.object = object;
            best.score = score;
        }
    }
    return best;
}

static bool readIntCall(KittyTraceMgr &trace, uintptr_t function, int &out) {
    kitty_rp_call_t call = trace.callFunction(function, 0, 0);
    if (call.status != KT_RP_CALL_SUCCESS) return false;
    const int value = static_cast<int>(static_cast<int32_t>(call.result.ptr));
    if (value <= 0 || value > 8192) return false;
    out = value;
    return true;
}

static bool collectEnemies(KittyMemoryMgr &mgr, unityscan::Scanner &scanner,
                           uintptr_t base, uintptr_t registry,
                           std::vector<Enemy> &out, Snapshot &info) {
    out.clear();
    info.valid = false;
    info.registry = registry;

    EnemyList list;
    if (!readEnemyList(scanner, registry, list)) {
        info.status = "enemy list invalid; rescanning";
        return false;
    }
    info.list_size = list.size;
    if (list.size == 0) {
        info.valid = true;
        info.status = "enemy list is empty";
        return true;
    }

    const std::vector<uintptr_t> aiPointers = scanner.readArray<uintptr_t>(list.items);
    if (aiPointers.empty()) {
        info.status = "enemy array unreadable";
        return false;
    }
    const int count = std::min(list.size, static_cast<int>(aiPointers.size()));

    if (!mgr.trace.attach()) {
        info.status = "trace attach failed";
        return false;
    }
    struct TraceDetach {
        KittyTraceMgr &trace;
        ~TraceDetach() { trace.detach(); }
    } trace_guard{mgr.trace};

    kitty_rp_call_t cameraCall = mgr.trace.callFunction(base + kRvaCameraGetMain, 0, 0);
    if (cameraCall.status != KT_RP_CALL_SUCCESS) {
        info.status = "Camera.main call failed";
        return false;
    }
    const uintptr_t camera = cameraCall.result.ptr;
    info.camera = camera;
    if (!camera || !scanner.readableAddr(camera) ||
        scanner.read<uintptr_t>(camera + kOffObjectCachedPtr, 0) == 0) {
        info.valid = true;
        info.status = "waiting for main camera";
        return true;
    }

    const int displayW = std::max(1, ani::screenWidth());
    const int displayH = std::max(1, ani::screenHeight());
    int unityW = displayW;
    int unityH = displayH;
    readIntCall(mgr.trace, base + kRvaScreenGetWidth, unityW);
    readIntCall(mgr.trace, base + kRvaScreenGetHeight, unityH);
    info.unity_w = unityW;
    info.unity_h = unityH;
    const float scaleX = static_cast<float>(displayW) / static_cast<float>(unityW);
    const float scaleY = static_cast<float>(displayH) / static_cast<float>(unityH);
    const float displayWf = static_cast<float>(displayW);
    const float displayHf = static_cast<float>(displayH);
    const float unityHf = static_cast<float>(unityH);

    bool callFailed = false;
    for (int i = 0; i < count; ++i) {
        const uintptr_t ai = aiPointers[static_cast<size_t>(i)];
        if (!scanner.readableAddr(ai)) continue;
        if (scanner.read<uintptr_t>(ai + kOffObjectCachedPtr, 0) == 0) continue;
        if (scanner.read<uint8_t>(ai + kOffAiSpawned, 0) == 0) continue;
        ++info.active;

        const int faction = scanner.read<int32_t>(ai + kOffAiFaction, 0);
        if (faction == 1) continue;
        ++info.hostile;

        const uintptr_t damage = scanner.read<uintptr_t>(ai + kOffAiCharacterDamage, 0);
        float hp = 0.0f;
        float maxHp = 0.0f;
        if (scanner.readableAddr(damage)) {
            hp = scanner.read<float>(damage + kOffCharacterDamageHp, 0.0f);
            maxHp = scanner.read<float>(damage + kOffCharacterDamageMaxHp, 0.0f);
        }
        if (!(hp > 0.0f) || !std::isfinite(hp)) continue;
        if (!(maxHp > 0.0f) || !std::isfinite(maxHp) || maxHp < hp) maxHp = hp;

        const uintptr_t transform = scanner.read<uintptr_t>(ai + kOffAiTransform, 0);
        if (!scanner.readableAddr(transform)) continue;
        if (scanner.read<uintptr_t>(transform + kOffObjectCachedPtr, 0) == 0) continue;

        float eyeHeight = scanner.read<float>(ai + kOffAiEyeHeight, 1.6f);
        if (!std::isfinite(eyeHeight) || eyeHeight < 0.2f || eyeHeight > 4.0f) {
            eyeHeight = 1.6f;
        }

        float feetWorld[3] = {};
        kitty_rp_call_t positionCall = mgr.trace.callFunctionSimd(
            base + kRvaTransformGetPosition, nullptr, 0, feetWorld, 3,
            transform, 0, 0);
        if (positionCall.status != KT_RP_CALL_SUCCESS) {
            callFailed = true;
            break;
        }
        if (!plausibleWorld(feetWorld)) continue;
        const float headWorld[3] = {feetWorld[0], feetWorld[1] + eyeHeight, feetWorld[2]};

        float feetScreen[3] = {};
        float headScreen[3] = {};
        kitty_rp_call_t feetCall = mgr.trace.callFunctionSimd(
            base + kRvaCameraWorldToScreenPoint, feetWorld, 3, feetScreen, 3,
            camera, 0, 0);
        kitty_rp_call_t headCall = mgr.trace.callFunctionSimd(
            base + kRvaCameraWorldToScreenPoint, headWorld, 3, headScreen, 3,
            camera, 0, 0);
        if (feetCall.status != KT_RP_CALL_SUCCESS ||
            headCall.status != KT_RP_CALL_SUCCESS) {
            callFailed = true;
            break;
        }
        if (!finiteVec(feetScreen) || !finiteVec(headScreen)) continue;
        if (feetScreen[2] <= 0.3f || headScreen[2] <= 0.3f) continue;

        const float feetX = feetScreen[0] * scaleX;
        const float feetY = (unityHf - feetScreen[1]) * scaleY;
        const float headX = headScreen[0] * scaleX;
        const float headY = (unityHf - headScreen[1]) * scaleY;
        const float cx = (feetX + headX) * 0.5f;
        const float top = std::min(headY, feetY);
        const float bottom = std::max(headY, feetY);
        if (cx < -120.0f || cx > displayWf + 120.0f ||
            bottom < -60.0f || top > displayHf + 60.0f) {
            continue;
        }

        Enemy enemy;
        enemy.ai = ai;
        enemy.head_x = headX;
        enemy.head_y = headY;
        enemy.feet_x = feetX;
        enemy.feet_y = feetY;
        enemy.distance = (feetScreen[2] + headScreen[2]) * 0.5f;
        enemy.hp = hp;
        enemy.max_hp = maxHp;
        enemy.faction = faction;
        out.push_back(enemy);
    }

    if (callFailed) {
        info.status = "remote call failed";
        return false;
    }
    info.valid = true;
    info.status = out.empty() ? "no enemies in view" : "tracking enemies";
    return true;
}

// --- Background worker -------------------------------------------------------
static void publishEmpty(const std::string &status, int scanMs = 0) {
    Snapshot snapshot;
    snapshot.scan_ms = scanMs;
    snapshot.status = status;
    setSnapshot(snapshot);
}

static void workerLoop() {
    uintptr_t registryClass = 0;
    uintptr_t registry = 0;
    std::chrono::steady_clock::time_point lastRegistryScan{};
    std::string idleStatus;
    int publishedIdle = 0;

    while (!g_worker_stop.load()) {
        KittyMemoryMgr *mgr = g_mgr.get();
        unityscan::Scanner *scanner = g_scanner.get();
        const uintptr_t base = g_il2cpp_base;
        const pid_t pid = g_attached_pid;
        const bool wantEsp = g_cfg_esp.load();

        if (!mgr || !scanner || base == 0 || pid <= 0 || !wantEsp ||
            !mgr->trace.isAlive() || !isGameForeground(pid)) {
            std::string status;
            if (!wantEsp) status = "ESP is off";
            else if (pid > 0 && !isGameForeground(pid)) status = "game is not in the foreground";
            else status = "waiting for game...";

            if (status != idleStatus || publishedIdle == 0) {
                publishEmpty(status);
                idleStatus = status;
                publishedIdle = 1;
            }
            registry = 0;
            lastRegistryScan = {};
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
            continue;
        }
        publishedIdle = 0;

        const auto started = std::chrono::steady_clock::now();

        if (!registryClass) {
            setStatus("resolving NPCRegistry class...");
            registryClass = scanner->findClass("NPCRegistry").klass;
            if (!registryClass) {
                setStatus("NPCRegistry class not found");
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                continue;
            }
        }

        EnemyList cachedList;
        const bool registryValid = registry && readEnemyList(*scanner, registry, cachedList);
        const bool cachedListEmpty = registryValid && cachedList.size == 0;
        const bool rescanDue =
            cachedListEmpty &&
            (started - lastRegistryScan) >= std::chrono::milliseconds(1000);
        if (!registryValid || rescanDue) {
            if (!registryValid) registry = 0;
            setStatus("finding live NPCRegistry object...");
            const RegistryPick pick = findRegistry(*scanner, registryClass);
            lastRegistryScan = std::chrono::steady_clock::now();
            if (!registryValid) {
                registry = pick.object;
            } else if (pick.object && pick.object != registry && pick.score > 0) {
                registry = pick.object;
            }
            if (!registry) {
                publishEmpty("waiting for a mission...");
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
                continue;
            }
        }

        std::vector<Enemy> enemies;
        Snapshot snapshot;
        const bool ok = collectEnemies(*mgr, *scanner, base, registry, enemies, snapshot);
        if (!ok) {
            EnemyList check;
            if (!readEnemyList(*scanner, registry, check)) registry = 0;
            snapshot.enemies.clear();
            snapshot.valid = false;
            snapshot.status = snapshot.status.empty() ? "scan failed" : snapshot.status;
        } else {
            snapshot.enemies = std::move(enemies);
        }

        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                                 std::chrono::steady_clock::now() - started).count();
        snapshot.scan_ms = static_cast<int>(elapsed);
        setSnapshot(snapshot);

        const long sleepMs = static_cast<long>(kScanIntervalMs) - static_cast<long>(elapsed);
        if (sleepMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        else std::this_thread::yield();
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

    auto scanner = std::make_unique<unityscan::Scanner>(*mgr, pid);
    if (!scanner->valid()) {
        result.error = "unityscan not ready";
        return result;
    }

    result.mgr = std::move(mgr);
    result.scanner = std::move(scanner);
    result.base = elf.base();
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

static void finishAttach() {
    AttachResult result;
    const bool ok = g_attach_task.take(result);
    g_attach_task.reset();
    if (!ok || result.error || !result.mgr || !result.scanner) {
        ani::notify(result.error ? result.error : "Attach failed (root required)", NotifyType::Error);
        return;
    }
    g_cfg_esp.store(s_esp);
    g_mgr = std::move(result.mgr);
    g_scanner = std::move(result.scanner);
    g_il2cpp_base = result.base;
    g_attached_pid = result.pid;
    g_detaching = false;
    g_probe_task.reset();
    publishEmpty("starting scan...");
    startWorker();
    ani::notify("Attached to game", NotifyType::Success);
}

static void finishDetach() {
    g_detach_task.take();
    g_detach_task.reset();
    g_detaching = false;
    g_scanner.reset();
    g_il2cpp_base = 0;
    g_attached_pid = 0;
    g_mgr.reset();
    g_probe_task.reset();
    publishEmpty("not attached");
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
            g_live_pid = pid;
        }
        g_probe_task.reset();
    }
}

static void updateLive() {
    if (g_detaching) return;
    if (g_mgr) {
        if (!g_mgr->trace.isAlive()) {
            detachProcess(false, true);
        }
        return;
    }
    if (!g_probe_task.valid()) {
        g_probe_task = ani::async::run([]() {
            return KittyMemoryEx::getProcessID(kGamePackage);
        });
    }
}

// --- Overlay drawing ---------------------------------------------------------
static void drawOverlay(const Snapshot &snap) {
    const float displayW = static_cast<float>(std::max(1, ani::screenWidth()));
    const float displayH = static_cast<float>(std::max(1, ani::screenHeight()));
    ImDrawList *draw = ImGui::GetBackgroundDrawList();
    const ImVec2 center(displayW * 0.5f, displayH * 0.5f);
    const ImU32 lineColor = ImGui::ColorConvertFloat4ToU32(
        ImVec4(s_line_color[0], s_line_color[1], s_line_color[2], s_line_color[3]));

    if (!s_esp) return;

    for (const Enemy &enemy : snap.enemies) {
        if (enemy.distance > s_max_distance) continue;

        const float cx = (enemy.head_x + enemy.feet_x) * 0.5f;
        const float top = std::min(enemy.head_y, enemy.feet_y);
        const float bottom = std::max(enemy.head_y, enemy.feet_y);
        const float boxHeight = std::max(8.0f, bottom - top);
        const float halfWidth = std::clamp(boxHeight * 0.20f, 8.0f, 160.0f);

        if (s_show_boxes) {
            draw->AddRect(ImVec2(cx - halfWidth, top),
                          ImVec2(cx + halfWidth, bottom),
                          IM_COL32(255, 255, 255, 235), 1.5f, 0, 1.8f);
        }

        if (s_show_health && enemy.max_hp > 0.0f) {
            const float ratio = std::clamp(enemy.hp / enemy.max_hp, 0.0f, 1.0f);
            const float barX = cx - halfWidth - 7.0f;
            const float barW = 4.0f;
            const float fillTop = bottom - boxHeight * ratio;
            draw->AddRectFilled(ImVec2(barX, top),
                                ImVec2(barX + barW, bottom),
                                IM_COL32(0, 0, 0, 185));
            const ImU32 hpColor = ratio > 0.5f ? IM_COL32(70, 235, 90, 255)
                                 : ratio > 0.25f ? IM_COL32(255, 205, 45, 255)
                                                 : IM_COL32(255, 60, 60, 255);
            draw->AddRectFilled(ImVec2(barX, fillTop),
                                ImVec2(barX + barW, bottom), hpColor);
        }

        if (s_draw_line) {
            const ImVec2 lineStart =
                s_line_start == 0 ? ImVec2(center.x, 20.0f)
                : s_line_start == 2 ? center
                                    : ImVec2(center.x, displayH - 20.0f);
            draw->AddLine(lineStart, ImVec2(cx, bottom),
                          lineColor, s_line_thickness);
        }

        if (s_show_distance) {
            char text[32];
            std::snprintf(text, sizeof(text), "%.0fm", enemy.distance);
            const ImVec2 textSize = ImGui::CalcTextSize(text);
            draw->AddText(ImVec2(cx - textSize.x * 0.5f, top - textSize.y - 2.0f),
                          IM_COL32(255, 215, 60, 255), text);
        }
    }
}

static std::string hexAddress(uintptr_t address) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "0x%llx",
                  static_cast<unsigned long long>(address));
    return buffer;
}

} // namespace

void ui_main() {
    pollAsync();
    g_cfg_esp.store(s_esp);

    const double now = ImGui::GetTime();
    if (now - g_last_poll > 0.5) {
        updateLive();
        g_last_poll = now;
    }

    Snapshot snap;
    {
        std::lock_guard<std::mutex> lock(g_snapshot_mutex);
        snap = g_snapshot;
    }

    ImGui::SetNextWindowPos(ImVec2(24.0f, 24.0f), ImGuiCond_FirstUseEver);
    ImGui::Begin("Battle Royale ESP", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    if (g_mgr) {
        ImGui::TextColored(ImVec4(0.25f, 1.0f, 0.35f, 1.0f), "Attached");
        ImGui::SameLine();
        ImGui::TextDisabled("PID %d", static_cast<int>(g_attached_pid));
    } else if (g_live_pid > 0) {
        ImGui::TextColored(ImVec4(1.0f, 0.80f, 0.25f, 1.0f), "Game found");
        ImGui::SameLine();
        ImGui::TextDisabled("PID %d - not attached", static_cast<int>(g_live_pid));
    } else {
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.35f, 1.0f),
                           "Open SWAT Fire Battleground first");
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
        ImGui::BeginDisabled(g_live_pid <= 0 || attaching || g_detaching);
        if (ImGui::Button(attaching ? "Attaching..." : "Attach to Battle Royale",
                          ImVec2(240.0f, 38.0f))) {
            startAttach(g_live_pid);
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
    ImGui::TextDisabled("Boxes, HP bars, distance and lines for real enemies.");
    ImGui::Spacing();

    if (s_esp) {
        ImGui::SetNextItemWidth(260.0f);
        ImGui::SliderFloat("Max distance", &s_max_distance, 10.0f, 300.0f, "%.0f m");

        if (ImGui::Button("Customize", ImVec2(130.0f, 32.0f))) {
            s_show_customize = !s_show_customize;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Box / health / line style");
    }

    ImGui::Spacing();
    if (ani::ui::toggle("Block screenshot", &s_block_ss)) {
        ani::blockSS(s_block_ss);
        ani::notify(s_block_ss ? "Screenshot blocking on" : "Screenshot blocking off", NotifyType::Success);
    }
    ImGui::TextDisabled("Hides the overlay from screenshots and recording.");

    ImGui::Separator();
    if (g_mgr) {
        if (snap.valid) {
            int shown = 0;
            for (const Enemy &enemy : snap.enemies) {
                if (enemy.distance <= s_max_distance) ++shown;
            }
            if (shown > 0) {
                ImGui::Text("Enemies detected: %d", shown);
            } else {
                ImGui::TextDisabled("No enemies in view");
            }
            ImGui::TextDisabled("Enemy list: %d  alive: %d  hostile: %d",
                                snap.list_size, snap.active, snap.hostile);
        } else {
            ImGui::TextDisabled("Waiting for mission data...");
        }

        if (!snap.status.empty()) {
            ImGui::TextDisabled("Status: %s", snap.status.c_str());
        }

        if (ImGui::CollapsingHeader("Diagnostics")) {
            ImGui::TextDisabled("unityscan: class/object/list scan");
            ImGui::TextDisabled("KittyMemory: field reads + trace calls");
            ImGui::Text("registry: %s", hexAddress(snap.registry).c_str());
            ImGui::Text("camera:   %s", hexAddress(snap.camera).c_str());
            ImGui::Text("unity screen: %dx%d  overlay: %dx%d",
                        snap.unity_w, snap.unity_h,
                        ani::screenWidth(), ani::screenHeight());
            ImGui::Text("scan time: %d ms", snap.scan_ms);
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
        ImGui::SetNextWindowPos(ImVec2(470.0f, 24.0f), ImGuiCond_FirstUseEver);
        ImGui::Begin("Customize ESP", &s_show_customize, ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Checkbox("Show box", &s_show_boxes);
        ImGui::Checkbox("Show health bar", &s_show_health);
        ImGui::Checkbox("Show distance", &s_show_distance);
        ImGui::Spacing();
        ImGui::Checkbox("Show line", &s_draw_line);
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
            s_show_boxes = true;
            s_show_health = true;
            s_show_distance = true;
            s_draw_line = true;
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

    if (s_esp) {
        drawOverlay(snap);
    }
}
