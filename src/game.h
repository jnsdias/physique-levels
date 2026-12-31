// Physique Levels: finding the leads' peds in the game, and on VISE also their bodies. This follows ViceHook (src/peddress.cpp,
// src/patterns.cpp and src/spawn.cpp, MIT License, Copyright (c) 2026 Ethan Aldrich).
#pragma once

namespace host {
using Controls = std::vector<std::pair<uint32_t, float>>;
const char* const PATTERN[5] = {
    "56 48 83 EC 20 E8 ? ? ? ? 48 85 C0 74 1E 48 89 C6 48 8B 00 BA 59 16 82 94 48 89 F1 FF 50 08 84 C0 74 09 48 89 F0",
    "48 83 EC 28 E8 ? ? ? ? 48 85 C0 74 09 48 8B 40 30 48 83 C4 28 C3 31 C0 EB F7 CC CC CC CC CC B8 11 05 00 00",
    "0F B6 05 ? ? ? ? BA 00 00 00 FF 01 C0 48 8D 44 40 01 41 89 D0 81 C2 00 00 00 01 41 C1 F8 18 4D 63 C0 49 01 C0 46 0F B6 44 01 18 49 83 F8 1E 74 E1 4A 8B 84 C1 A0 00 00 00 48 8B 40 18 C3",
    "0F B6 05 ? ? ? ? 01 C0 48 8D 04 40 8A 4C 07 18 80 F9 1E 0F 84 ? ? ? ? 0F B6 C1 48 8B 94 C7 A0 00 00 00 48 85 D2 74 09 48 8B 06 48 89 F1 FF 50 60 48 89 F9 E8 ? ? ? ? 0F B6 0D ? ? ? ? 0F B6 8C 08 C0 00 00 00 48 81 F9 FF 00 00 00",
    "41 57 41 56 41 55 41 54 56 57 55 53 48 83 EC 58 C5 F8 29 7C 24 40 C5 F8 29 74 24 30 80 B9 E8 00 00 00 01"};
const char* const PATTERN_NAME[5] = {"entity_ref", "ecs_entity", "comp_by_type", "comp_walk", "param_set"};
const uint8_t *at[5], *type_a, *type_b;
// The world's peds, for the doubles of the wardrobe and of scenes (ViceHook's worldGetAll: src/spawn.cpp).
const char* const PED_POOL = "48 83 EC 28 E8 ? ? ? ? 48 8B 0D ? ? ? ? 2B 41 10 89 C1 C1 F9 1F";
const char* const ENTITY_HANDLE = "41 56 56 57 53 48 83 EC 38 C5 F8 57 C0 48 89 D6 48 89 CF C5 F8 29 44 24 20 41 83 F8 02 74 20 41 83 F8 01 75 1E";
const uint8_t *ped_pool, *entity_handle;

std::vector<const uint8_t*> scan(const uint8_t* from, const uint8_t* to, const char* text) {
    std::vector<int> want;
    for (const char* s = text; *s;) {
        if (*s == ' ') { ++s; continue; }
        if (*s == '?') { want.push_back(-1), ++s; continue; }
        want.push_back(int(strtol(s, nullptr, 16))), s += 2;
    }
    std::vector<const uint8_t*> out;
    for (const uint8_t* p = from; p + want.size() <= to; ++p) {
        p = static_cast<const uint8_t*>(memchr(p, want[0], size_t(to - want.size() - p) + 1));
        if (!p) break;
        size_t i = 1;
        while (i < want.size() && (want[i] < 0 || p[i] == want[i])) ++i;
        if (i == want.size()) out.push_back(p);
    }
    return out;
}
struct Code { const uint8_t *base = nullptr, *end = nullptr, *from = nullptr, *to = nullptr; };
const uint8_t* global(const uint8_t* p) { int32_t d; memcpy(&d, p, 4); return p + 4 + d; }
// The game's code, known by build 1.0.2.1's date.
bool find_code(Code& code, std::string& why) {
    static HMODULE all[1024];
    DWORD need = 0;
    const uint8_t* base = nullptr;
    if (K32EnumProcessModules(GetCurrentProcess(), all, sizeof all, &need))
        for (DWORD i = 0; i < need / sizeof(HMODULE) && i < 1024 && !base; ++i) {
            const auto b = reinterpret_cast<const uint8_t*>(all[i]);
            const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(b + reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_lfanew);
            if (nt->FileHeader.TimeDateStamp == 0x6AF783D4 && nt->OptionalHeader.SizeOfImage >= (64u << 20)) base = b;
        }
    if (!base) return why = "this isn't game 1.0.2.1", false;
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const uint8_t *end = base + nt->OptionalHeader.SizeOfImage, *from = nullptr, *to = nullptr;
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) if (!memcmp(s[i].Name, ".text", 6)) from = base + s[i].VirtualAddress, to = from + s[i].Misc.VirtualSize;
    if (!from || to > end) return why = "the game's code wasn't found", false;
    code = {base, end, from, to};
    return true;
}
bool locate_peds(const Code& c, std::string& why) {
    const auto pool = scan(c.from, c.to, PED_POOL), handle = scan(c.from, c.to, ENTITY_HANDLE);
    if (pool.size() != 1 || handle.size() != 1) return why = "the list of peds found " + std::to_string(pool.size()) + " and " + std::to_string(handle.size()) + " times", false;
    const uint8_t* const at_pool = global(pool[0] + 12);
    if (at_pool < c.base || at_pool + 8 > c.end) return why = "the list of peds is outside the game", false;
    ped_pool = at_pool, entity_handle = handle[0];
    return true;
}
// Another build, or anything not found exactly once: the mod stays off.
bool locate(std::string& why) {
    Code c;
    if (!find_code(c, why) || !locate_peds(c, why)) return false;
    for (int i = 0; i < 5; ++i) {
        const auto m = scan(c.from, c.to, PATTERN[i]);
        if (m.size() != 1) return why = std::string(PATTERN_NAME[i]) + " found " + std::to_string(m.size()) + " times", false;
        at[i] = m[0];
    }
    type_a = global(at[3] + 3), type_b = global(at[3] + 62);
    return (type_a > c.base && type_a < c.end && type_b > c.base && type_b < c.end) || (why = "a type is outside the game", false);
}
bool copy(uint64_t from, void* out, size_t n) {
    SIZE_T got = 0;
    return from > 0x10000 && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(from), out, n, &got) && got == n;
}
template <class T> bool peek(uint64_t from, T& out) { return copy(from, &out, sizeof out); }
__attribute__((noinline)) uint64_t raw_call(const uint8_t* f, uint64_t a) { return reinterpret_cast<uint64_t (*)(uint64_t)>(reinterpret_cast<uintptr_t>(f))(a); }
__attribute__((noinline)) bool guarded(const uint8_t* f, uint64_t a, uint64_t* out) { __try { *out = raw_call(f, a); return true; } __except (1) { return false; } }
__attribute__((noinline)) void raw_set(uint64_t store, uint32_t id, float v) { reinterpret_cast<void (*)(uint64_t, uint32_t, float)>(reinterpret_cast<uintptr_t>(at[4]))(store, id, v); }
__attribute__((noinline)) bool guarded_set(uint64_t store, uint32_t id, float v) { __try { raw_set(store, id, v); return true; } __except (1) { return false; } }

// Mode 0 only looks the handle up; the others make one, which the game's pools don't bear for all.
__attribute__((noinline)) void raw_handle(uint64_t entity, uint64_t* out) { reinterpret_cast<void (*)(uint64_t, uint64_t*, int)>(reinterpret_cast<uintptr_t>(entity_handle))(entity, out, 0); }
__attribute__((noinline)) bool guarded_handle(uint64_t entity, uint64_t* out) { __try { raw_handle(entity, out); return true; } __except (1) { return false; } }
// Only the leads' models: for all others it stays at reading memory. The lookup can still make an id for a ped that has none yet,
// under a lock of the game's, so it isn't for every ped in the street.
void world_peds(std::vector<std::array<uint64_t, 2>>& out, const uint64_t* models) {
    if (!models[0] && !models[1]) return;
    struct { uint64_t storage; uint32_t stride, capacity, used, x; uint64_t pages, free, slots; uint32_t mask, y; } h;
    uint64_t at_pool = 0;
    if (!peek(uint64_t(ped_pool), at_pool) || !peek(at_pool, h) || h.stride < 0x40 || h.stride > 0x4000 || !h.capacity || h.capacity > 65536 || !h.mask || h.used > h.capacity) return;
    std::vector<uint32_t> flags(h.capacity);
    if (!copy(h.slots, flags.data(), flags.size() * 4)) return;
    for (uint32_t i = 0; i < h.capacity; ++i) {
        const uint64_t entity = h.storage + uint64_t(i) * h.stride;
        uint8_t type = 0;
        uint64_t info = 0, model = 0;  // what GET_ENTITY_MODEL returns: [[entity + 0x20] + 0x60]
        if ((flags[i] & h.mask) != h.mask || !peek(entity + 0x30, type) || type != 3 || !peek(entity + 0x20, info) || !peek(info + 0x60, model) || !model || (model != models[0] && model != models[1])) continue;
        alignas(16) uint64_t k[2] = {};
        if (!guarded_handle(entity, k)) return;  // one fault is enough for this look
        bool good = true;
        for (const uint64_t c : k) good = good && c && c != ~0ull && uint32_t(c) != 0xFFFFFFFFu && (c >> 32) != 0xFFFFFFFFu;
        if (good) out.push_back({k[0], k[1]});
    }
}
uint64_t store_of(const uint64_t ped[2]) {
    constexpr uint64_t IS_ENTITY_A_PED = 0xD225B15A307E896E;
    if (!(ped[0] || ped[1]) || !(vh::invoke<int>(IS_ENTITY_A_PED, Entity{ped[0], ped[1]}) & 0xFF)) return 0;
    uint64_t object = 0, being = 0, part = 0, inner = 0, table = 0, store = 0;
    uint32_t ecs = 0;
    uint8_t a = 0, b = 0, slot = 0x1E, index = 0xFF;
    alignas(16) uint64_t ref[2] = {ped[0], ped[1]};
    if (!guarded(at[0], reinterpret_cast<uint64_t>(ref), &object) || !peek(object + 0x9C, ecs) || !ecs) return 0;
    if (!guarded(at[1], ecs, &being) || !being || !peek(uint64_t(type_a), a) || !peek(uint64_t(type_b), b)) return 0;
    for (int k = 0; k < 6 && slot == 0x1E; ++k) if (!peek(being + 0x18 + uint64_t(a) * 6 + k, slot)) return 0;
    if (slot == 0x1E || !peek(being + 0xA0 + uint64_t(slot) * 8, part) || !peek(part + 8, inner) || !inner) return 0;
    if (!guarded(at[2], inner, &table) || !peek(table + 0xC0 + b, index) || index == 0xFF || !peek(table + 0x10 + uint64_t(index) * 8, store)) return 0;
    return store;
}
bool controls_read(const uint64_t ped[2], Controls& out) {
    struct Entry { uint32_t id, type; uint16_t x, slot; };
    const uint64_t store = store_of(ped);
    uint64_t list = 0, values = 0;
    uint32_t n = 0;
    if (!store || !peek(store + 0x20, list) || !peek(store + 0x50, n) || !peek(store + 0x68, values) || !n || n > 50000) return false;
    std::vector<Entry> entries(n);
    if (!copy(list, entries.data(), n * sizeof(Entry))) return false;
    // all values at once: this runs in every frame
    constexpr uint32_t NUMBER = 0x2DEEFADD;
    size_t slots = 0;
    for (const Entry& e : entries) if (e.type == NUMBER) slots = std::max(slots, size_t(e.slot) + 1);
    std::vector<float> all(slots);
    if (!slots || !copy(values, all.data(), slots * sizeof(float))) return false;
    for (const Entry& e : entries) if (e.type == NUMBER) out.push_back({e.id, all[e.slot]});
    return !out.empty();
}
bool control_write(const uint64_t ped[2], uint32_t id, float value) {
    const uint64_t store = value >= -10 && value <= 10 ? store_of(ped) : 0;
    return store && guarded_set(store, id, value);
}
}  // namespace host
