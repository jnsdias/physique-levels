// Physique Levels: each strength level of Jason and Lucia gets a clearer body. Looks only: it reads which of the game's
// bodies a ped has and adds to it. Strength, health, training, the skin and the save are left alone; off or unloaded, the game's body is back.
#ifdef VISE
#include "host_vise.h"
#else
#include "kerosene_addon.h"
#include "nativecaller.h"
#endif
#include "body_parts.h"
#include "body_tables.h"
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#ifndef VISE
#include "game.h"
#endif

#define MOD_VERSION "1.1.0"

namespace {
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77, GET_ENTITY_MODEL = 0x6DEF2C9A2589560C;
constexpr uint64_t PERS_CHARACTER = 0xCFF4391AEED220A9, PERS_PED = 0x9351E011CE38F58E;
constexpr uint32_t CHARACTER[] = {0x072B3FF4, 0xD058819F};
const char* const NAME[] = {"Jason", "Lucia"};
using Handle = std::array<uint64_t, 2>;
#ifdef VISE
const host::Api* const api = &host::vise_api;
#else
const KeroseneApiV1* api = nullptr;
#endif
float low[PARTS], high[PARTS];
bool enabled[2] = {true, true};  // a switch for each of them
uint64_t model[2] = {};
char status[160] = "Waiting for Jason or Lucia";

// The game's body for each strength level and weight (level * 4 + weight; 16: Lucia's fifth). The heavier ones are shared by levels.
const int ROW[2][17] = {{0, 1, 2, 3, 4, 5, 5, 5, 6, 7, 5, 5, 8, 7, 7, 7, -1}, {0, 1, 2, 3, 4, 5, 5, 5, 6, 7, 5, 5, 8, 7, 7, 7, 9}};
const float LEAN[4] = {1, 0.67f, 0.33f, 0};  // how much of what a level takes off in fat is left at each weight
// Weight: what each one adds in fat, by part, and what is left to see of the abs. The muscle is the strength's at every weight
// (the game's own heavier bodies lose most of it, and are often the same for three weights).
// The arm and back muscle gives way as the trunk gets wider: with all of it the arm sinks into the side of the body.
// armfat: the least fat on the upper arm (forearm and shoulder 0.7 of it), so that the arms gain with the rest. Jason's have no room.
// triceps: on their own, big ones are a point that goes into the trunk.
enum { FAT, ABS, ARM, ARMFAT, TRICEPS };
const float WEIGHTS[2][5][4] = {{{0, 0.2f, 0.4f, 0.65f}, {1, 0.6f, 0.3f, 0}, {1, 0.9f, 0.8f, 0.65f}, {-1, -1, -1, -1}, {1, 0.9f, 0.8f, 0.65f}},
                                {{0, 0.2f, 0.4f, 0.65f}, {1, 0.6f, 0.3f, 0}, {1, 0.9f, 0.75f, 0.55f}, {-1, 0.2f, 0.38f, 0.55f}, {1, 0.7f, 0.35f, 0}}};
struct Hold { const char* part; float share; };
const Hold HOLD[] = {{"upper_arm_muscle", 1}, {"biceps", 1}, {"back_muscle", 1}, {"shoulder_muscle", 0.5f}, {"forearm_muscle", 0.5f}};
struct Share { const char* part; float share; };
const Share SHARE[] = {{"belly_fat", 1}, {"love_handles", 0.8f}, {"chest_fat", 0.6f}, {"hip_fat", 0.6f}, {"butt_fat", 0.6f}, {"thigh_fat", 0.6f},
                       {"calf_fat", 0.3f}, {"shoulder_fat", 0.4f}, {"upper_arm_fat", 0.35f}, {"forearm_fat", 0.3f}, {"back_fat", 0.4f}, {"neck_fat", 0.5f}};
int row(int who, int level, int weight) { return ROW[who][level > 3 ? 16 : level * 4 + weight]; }
constexpr uint64_t CHAR_ID = 0x0CDE8ACB5D22736D, ATTR_GET = 0x5BEA2E0B99571F5A;
constexpr int WEIGHT = 14, MUSCLE = 29;
struct Body { Handle ped; int who, column, level, weight; double unknown; bool applied, ours = false; int fights = 0, quick = 0; double calm = 0, still = 0; };
std::vector<Body> bodies;

Handle handle(const Entity& e) { Handle h; static_assert(sizeof e == sizeof h); memcpy(h.data(), &e, sizeof h); return h; }
Entity entity(const Handle& h) { Entity e; memcpy(&e, h.data(), sizeof e); return e; }
uint64_t model_of(const Handle& h) { return h[0] || h[1] ? vh::invoke<uint64_t>(GET_ENTITY_MODEL, entity(h)) : 0; }
void log(const char* text) { api->log(api->context, KEROSENE_LOG_INFO, text); }

// The parts a body of the game can leave as the last one had them (measured in every change of body in the game).
const char* const LEFT[] = {"butt_size", "breast_height", "back_muscle", "calf_muscle", "belly_muscle", "love_handles_muscle", "triceps"};
bool left_behind(int i) {
    for (const char* p : LEFT) if (!strcmp(PART[i], p)) return true;
    return false;
}
// Which of the game's bodies this is: its column, or -1. The values are the ped's own, without what any addon added. The nearest one
// counts: after a change of level a value of the last one can stay behind (seen: butt_size). Two levels are 0.9 or more
// apart in all, but for two of Jason's heavier bodies (0.4).
int column_of(const Handle& ped, int who) {
    float own[PARTS], now[PARTS];
    bool has[PARTS];
    int n = 0;
    for (int i = 0; i < PARTS; ++i) n += has[i] = api->ped_body_get(api->context, ped.data(), PART[i], &now[i], &own[i]) == KEROSENE_OK;
    if (n < PARTS / 2) return -1;
    const auto table = who ? GAME_Lucia : GAME_Jason;
    // first without the parts that stay behind: the bodies are 0.4 or more apart in the others
    const auto off = [&](int c, int i) {
        const float d = std::fabs(own[i] - table[c][i]);
#ifdef VISE  // a new value of the game's that is just what we had set there still counts as ours
        return std::fmin(d, std::fabs(now[i] - table[c][i]));
#else
        return d;
#endif
    };
    float least = 0.15f;
    int sure = -1;
    for (int c = 0; c < (who ? COLS_Lucia : COLS_Jason); ++c) {
        float apart = 0;
        for (int i = 0; i < PARTS; ++i) if (has[i] && !left_behind(i)) apart += off(c, i);
        if (apart < least) least = apart, sure = c;
    }
    if (sure >= 0) return sure;
    float best = 9, second = 9;
    int column = -1;
    for (int c = 0; c < (who ? COLS_Lucia : COLS_Jason); ++c) {
        float apart = 0;
        for (int i = 0; i < PARTS; ++i) if (has[i]) apart += off(c, i);
        if (apart < best) second = best, best = apart, column = c;
        else if (apart < second) second = apart;
    }
    return best < 0.4f || (best < 0.9f && second - best > 0.25f) ? column : -1;  // a part or two can be left from the body before
}
int attribute(int who, int which) {
    const int id = vh::invoke<int>(CHAR_ID, CHARACTER[who]);
    return id < 0 ? -1 : vh::invoke<int>(ATTR_GET, id, which);
}
bool shows(int who, int level, int weight, int column) {
    return level >= 0 && (level == 4 ? who && column >= 9 : ROW[who][level * 4 + weight] == column);
}
// The level and weight behind a body: the training's when that body belongs to them. It doesn't between a change and the
// next time the game dresses the ped: then the ones before, and without any the lowest that has the body.
void find_level(Body& b) {
    const int m = attribute(b.who, MUSCLE), w = attribute(b.who, WEIGHT);
    int level = m == 40 ? 0 : m == 60 ? 1 : m == 80 ? 2 : m == 90 ? 3 : m == 100 ? 3 + b.who : -1;
    int weight = w == 60 ? 1 : w == 80 ? 2 : w == 100 ? 3 : 0;
    if (!shows(b.who, level, weight, b.column)) level = b.level, weight = b.weight;
    if (!shows(b.who, level, weight, b.column)) {
        level = 4, weight = 0;
        for (int i = 15; i >= 0; --i) if (ROW[b.who][i] == b.column) level = i / 4, weight = i % 4;
    }
    if (level != b.level || weight != b.weight) b.applied = false;
    b.level = level, b.weight = weight;
}
float wanted(const Body& b, int i) {
    const auto game = b.who ? GAME_Lucia : GAME_Jason;
    const char* part = PART[i];
    float value, more = (b.who ? ADD_Lucia : ADD_Jason)[b.level][i];
    if (strstr(part, "_muscle") || !strcmp(part, "biceps") || !strcmp(part, "triceps")) {
        value = game[row(b.who, b.level, 0)][i] + more;
        if (value > 0 && (!strcmp(part, "belly_muscle") || !strcmp(part, "love_handles_muscle"))) value *= WEIGHTS[b.who][ABS][b.weight];
        if (value > 0 && !strcmp(part, "triceps")) value *= WEIGHTS[b.who][TRICEPS][b.weight];
        for (const Hold& h : HOLD) if (value > 0 && !strcmp(part, h.part)) value *= 1 - h.share * (1 - WEIGHTS[b.who][ARM][b.weight]);
    } else {
        float share = 0;
        for (const Share& f : SHARE) if (!strcmp(part, f.part)) share = f.share;
        if (share > 0 && more < 0) more *= LEAN[b.weight];
        value = game[b.column][i] + more + share * WEIGHTS[b.who][FAT][b.weight];
        const float least = WEIGHTS[b.who][ARMFAT][b.weight];
        if (least >= 0 && !strcmp(part, "upper_arm_fat")) value = std::fmax(value, least);
        if (least >= 0 && (!strcmp(part, "forearm_fat") || !strcmp(part, "shoulder_fat"))) value = std::fmax(value, 0.7f * least);
    }
    return std::fmin(high[i], std::fmax(low[i], value));
}
// All parts as they are now, in one go: this is asked in every frame.
struct Shape { bool has[PARTS] = {}; float now[PARTS] = {}; };
Shape shape_of(const Handle& ped) {
    Shape s;
    if (!model_of(ped)) return s;  // gone
#ifndef VISE
    // Kerosene's ped_body_get reads the whole body for each part. ViceHook's own reading gives all of it at once.
    struct Control { uint32_t id; float value; };
    static const auto read = [] {
        const HMODULE m = GetModuleHandleA("ViceHook.dll");
        return m ? reinterpret_cast<int (*)(Ped, Control*, int)>(reinterpret_cast<void*>(GetProcAddress(m, "pedBody"))) : nullptr;
    }();
    if (read) {
        static Control all[512];
        const int n = std::min(read(entity(ped), all, 512), 512);
        for (int i = 0; i < PARTS; ++i)
            for (const auto& part : bodyshape::kControls) if (!strcmp(part.key, PART[i]))
                for (int k = 0; k < n; ++k) {
                    if (all[k].id == part.more) s.now[i] += all[k].value, s.has[i] = true;
                    else if (part.less && all[k].id == part.less) s.now[i] -= all[k].value;
                }
        return s;
    }
#endif
    for (int i = 0; i < PARTS; ++i) s.has[i] = api->ped_body_get(api->context, ped.data(), PART[i], &s.now[i], nullptr) == KEROSENE_OK;
    return s;
}
// The game puts its own body back when it dresses the ped, and sometimes a part a moment later.
bool drifted(const Body& b, const Shape& s) {
    for (int i = 0; i < PARTS; ++i) if (s.has[i] && std::fabs(s.now[i] - wanted(b, i)) > 0.01f) return true;
    return false;
}
// Moved, but not to the game's own value: another mod's doing.
bool meddled(const Body& b, const Shape& s) {
    const auto game = (b.who ? GAME_Lucia : GAME_Jason)[b.column];
    for (int i = 0; i < PARTS; ++i)
        if (s.has[i] && !left_behind(i) && std::fabs(s.now[i] - wanted(b, i)) > 0.01f && std::fabs(s.now[i] - game[i]) > 0.01f) return true;
    return false;
}
void apply(Body& b, const Shape& s) {
    int refused = 0;
    for (int i = 0; i < PARTS; ++i) {
        const float want = wanted(b, i);
        const float apart = std::fabs(s.now[i] - want);
        if (!s.has[i] || (b.applied && apart < 1e-4f)) continue;
        // The same value twice may count as nothing to do: a step beside it first when the game moved the part.
        if (b.ours && apart > 0.01f) api->ped_body_set(api->context, b.ped.data(), PART[i], std::fmax(low[i], want - 0.02f));
        const int32_t r = api->ped_body_set(api->context, b.ped.data(), PART[i], want);
        if (r != KEROSENE_OK && r != KEROSENE_NOT_FOUND) ++refused;
    }
    if (!b.applied) {
        char text[160];
        snprintf(text, sizeof text, "%s: level %d, weight %d (game body %d), %d values refused", NAME[b.who], b.level + 1, b.weight + 1, b.column, refused);
        log(text);
    }
    b.applied = b.ours = true;
}
void give_back(Body& b) {
    if (b.ours) api->ped_body_clear(api->context, b.ped.data(), nullptr);
    b.applied = b.ours = false;
}
// The two leads and every other ped with their model (the wardrobe and some scenes show a double).
void find(std::vector<Body>& now) {
    std::vector<Handle> peds = {handle(vh::invoke<Entity>(PLAYER_PED_ID))};
    for (int who = 0; who < 2; ++who) {
        const Handle ped = handle(vh::invoke<Entity>(PERS_PED, vh::invoke<Entity>(PERS_CHARACTER, CHARACTER[who])));
        const uint64_t m = model_of(ped);
        if (!m) continue;
        // Playing as somebody else's model: that ped is no lead's body.
        if (!model[who] && column_of(ped, who) >= 0) model[who] = m;
        peds.push_back(ped);
    }
#ifdef VISE
    host::world_peds(peds, model);
#else
    // Kerosene's world_list asks the game about every ped there is, too much for several times a second: only if ours isn't there.
    uint64_t all[256][2];
    uint32_t n = 0;
    if (host::ped_pool) host::world_peds(peds, model);
    else if (api->world_list(api->context, KEROSENE_ENTITY_PED, nullptr, all, 256, &n) == KEROSENE_OK)
        for (uint32_t i = 0; i < n && i < 256; ++i) peds.push_back({all[i][0], all[i][1]});
#endif
    for (const Handle& p : peds) {
        const uint64_t m = model_of(p);
        const int who = !m ? -1 : m == model[0] ? 0 : m == model[1] ? 1 : -1;
        bool known = who < 0 || !enabled[who] || now.size() >= 12;
        for (const Body& b : now) known = known || b.ped == p;
        if (!known) now.push_back({p, who, -1, -1, 0, 0, false});
    }
}
// Two mods shaping the same body undo each other. Said once: known ones by name, others by our values being moved again and again.
bool warned = false;
void warn(const std::string& what) {
    if (warned) return;
    warned = true;
    const std::string text = "Physique Levels: " + what + " also changes bodies. Use only one of them.";
    log(text.c_str());
    api->notify(api->context, text.c_str());
}
void look_for_others() {
    // At the start and a minute later: mods load with the game, and going through the list takes a few milliseconds.
    static ULONGLONG next = 0;
    static int looks = 0;
    if (warned || looks == 2 || GetTickCount64() < next) return;
    next = GetTickCount64() + 60000, ++looks;
    static HMODULE all[1024];
    DWORD need = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &need)) return;
    for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 1024; ++i) {
        char name[MAX_PATH] = "";
        K32GetModuleBaseNameA(GetCurrentProcess(), all[i], name, MAX_PATH);
        for (const char* other : {"modmee", "heavyweight", "heavy_weight", "heavy-weight", "bodysurgery", "body_surgery"})
            if (!_strnicmp(name, other, strlen(other))) return warn(name);
    }
}
void look() {
    look_for_others();
    std::vector<Body> now;
    find(now);
    for (Body& b : now)
        for (const Body& old : bodies) if (old.ped == b.ped && old.who == b.who) b = old;
    for (Body& old : bodies) {
        bool kept = false;
        for (const Body& b : now) kept = kept || b.ped == old.ped;
        if (!kept) give_back(old);
    }
    if (now.size() != bodies.size()) {
        char text[64];
        int count[2] = {0, 0};
        for (const Body& b : now) ++count[b.who];
        snprintf(text, sizeof text, "bodies found: Jason %d, Lucia %d", count[0], count[1]);
        log(text);
    }
    bodies = now;
}
// One body: which of the game's it is now, and ours on top of it. Seldom more than one look: only what changed is worked out again.
void care(Body& b, const Shape& s, double passed) {
    const bool moved = b.applied && drifted(b, s);
    if (b.calm > 3) b.fights = 0;
    if (b.applied && !moved) {
        b.unknown = 0;
        find_level(b);  // training can go on without another body of the game's
        if (!b.applied) apply(b, s);
        return;
    }
    const int c = column_of(b.ped, b.who);
    if (c >= 0) {
        b.unknown = 0;
        if (c != b.column) b.column = c, b.applied = false;
#ifdef VISE
        for (int i = 0; i < PARTS; ++i) api->settle(b.ped.data(), PART[i], (b.who ? GAME_Lucia : GAME_Jason)[c][i]);
#endif
        find_level(b);
        if (b.applied && b.calm > 0.5 && meddled(b, s)) if (b.calm = 0, ++b.fights == 15) warn("Something else");
        apply(b, s);
    } else if ((b.unknown += passed) > 2 && b.ours) {  // a body that isn't one of a level's: the game's stays
        char text[96];
        snprintf(text, sizeof text, "%s: not a level's body now, the game's is back", NAME[b.who]);
        log(text), give_back(b);
    }
}
void on_tick(void*, double dt) {
#ifdef VISE
    host::seen.ok = false;
#endif
    static double wait = 0;
    static size_t turn = 0;
    if (!enabled[0] && !enabled[1]) return;
    // New clothes bring the game's body back: ours follows in the same frame. Not for ever against something that keeps moving it.
    for (Body& b : bodies) {
        b.calm += dt, b.still += dt;
        if (!b.applied || b.quick >= 20) continue;
        const Shape s = shape_of(b.ped);
        if (drifted(b, s)) ++b.quick, b.still = 0, care(b, s, 0);
        else if (b.still > 0.2) b.quick = 0;
    }
    if ((wait += dt) < 0.1) return;
    wait = 0;
    if (turn >= bodies.size()) return turn = 0, look();  // the search and each body take turns, to stay light
    static int levels[2] = {-1, -1};
    if (!turn) levels[0] = levels[1] = -1;
    Body& b = bodies[turn++];
    const Shape s = shape_of(b.ped);
    if (b.quick >= 20 && b.still > 3 && b.applied && !drifted(b, s)) b.quick = 0;
    care(b, s, 0.1 * double(bodies.size() + 1));
    if (!b.unknown) levels[b.who] = b.level;
    if (turn < bodies.size()) return;
    char one[2][24];
    for (int w = 0; w < 2; ++w) levels[w] < 0 ? snprintf(one[w], sizeof one[w], enabled[w] ? "-" : "off") : snprintf(one[w], sizeof one[w], "level %d", levels[w] + 1);
    snprintf(status, sizeof status, "Jason %s, Lucia %s", one[0], one[1]);
}
int WHO[2] = {0, 1};  // the switches' user data
void on_enabled(void* user, int32_t on) {
    const int who = *static_cast<int*>(user);
    if (enabled[who] == (on != 0)) return;
    enabled[who] = on != 0;
    char text[64];
    snprintf(text, sizeof text, on ? "%s: on" : "%s: off, the game's body is back", NAME[who]);
    log(text);
    if (on) return;
    std::vector<Body> others;
    for (Body& b : bodies) if (b.who == who) give_back(b); else others.push_back(b);
    bodies = others;
    if (!enabled[0] && !enabled[1]) snprintf(status, sizeof status, "Off: the game's bodies");
}
}  // namespace

#ifdef VISE
#include "entry_vise.h"
#else
namespace {
void on_status(void*, char* out, uint32_t n) { snprintf(out, n, "%s", status); }
}  // namespace
#define ADDON_ID "io.github.jnsdias.physique-levels"
KEROSENE_ADDON_MANIFEST(ADDON_ID, "Physique Levels", MOD_VERSION, 4);
extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR, out->abi_minor = 4;
    snprintf(out->id, sizeof out->id, ADDON_ID);
    snprintf(out->name, sizeof out->name, "Physique Levels");
    snprintf(out->version, sizeof out->version, MOD_VERSION);
    return KEROSENE_OK;
}
extern "C" KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* a) {
    if (a->abi_major != KEROSENE_ADDON_ABI_MAJOR || !KEROSENE_API_HAS(a, ped_body_info)) return KEROSENE_UNSUPPORTED_ABI;
    api = a;
    void* c = a->context;
    for (uint64_t n : {PLAYER_PED_ID, GET_ENTITY_MODEL, PERS_CHARACTER, PERS_PED, CHAR_ID, ATTR_GET}) if (!nativeExists(n)) return KEROSENE_ERROR;
    KeroBodyPartV1 p = {};
    p.size = sizeof p;
    int found = 0;
    for (uint32_t i = 0; a->ped_body_info(c, i, &p) == KEROSENE_OK; ++i)
        for (int k = 0; k < PARTS; ++k) if (!strcmp(p.name, PART[k])) low[k] = p.low, high[k] = p.high, ++found;
    if (found != PARTS) return KEROSENE_ERROR;
    host::Code code;
    std::string why;
    if (!host::find_code(code, why) || !host::locate_peds(code, why)) log(("Kerosene's list of peds is used: " + why).c_str());
    const KeroMenu page = a->menu_create(c, "Physique Levels");
    for (int w = 0; w < 2; ++w) {
        const std::string label = std::string("Clearer Levels: ") + NAME[w], about = std::string("Each strength level of ") + NAME[w] + " shows more in the body. Looks only. Off: the game's own body.";
        a->item_set_saved(c, a->add_toggle(c, page, label.c_str(), about.c_str(), 1, on_enabled, &WHO[w]), 1);
    }
    a->add_info(c, page, "Now", "The level each body shows.", on_status, nullptr);
    a->register_tick(c, on_tick, nullptr);
    return KEROSENE_OK;
}
#endif
