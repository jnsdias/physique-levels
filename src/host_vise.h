// Physique Levels on VISE: what the Kerosene addon API gives the mod, done here. VISE has no body controls of its own; reaching
// them follows ViceHook (src/peddress.cpp and src/patterns.cpp, MIT License, Copyright (c) 2026 Ethan Aldrich).
#pragma once
#include <vise.h>
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "body_parts.h"

typedef struct Entity { uint64_t a, b; } Entity;
typedef Entity Ped;
enum { KEROSENE_OK = 0, KEROSENE_ERROR = 1, KEROSENE_NOT_FOUND = 2, KEROSENE_LOG_INFO = 0, KEROSENE_ENTITY_PED = 0 };

namespace host {
const vise_host_api_v1* vise = nullptr;
void log(const char* text) {
    const std::string line = std::string("physique_levels: ") + text;
    if (vise && vise->log) vise->log(vise->ctx, VISE_LOG_INFO, vise_str_view_t{line.c_str(), line.size()});
}
}  // namespace host

namespace vh {
inline void push(vise_native_ctx_v1& c, const Entity& e) { c.args[c.arg_count++] = e.a, c.args[c.arg_count++] = e.b; }
template <class T> void push(vise_native_ctx_v1& c, T v) { c.args[c.arg_count] = 0, memcpy(&c.args[c.arg_count++], &v, sizeof v); }
template <class R, class... A> R invoke(uint64_t id, A... args) {
    vise_native_ctx_v1 c = {};
    c.size = sizeof c;
    (push(c, args), ...);
    R out = {};
    if (host::vise->invoke_native(host::vise->ctx, id, &c) == VISE_OK) memcpy(&out, c.returns, sizeof out);
    return out;
}
}  // namespace vh

#include <game.h>

namespace host {
using Key = std::array<uint64_t, 2>;
struct Kept { float own, set; };  // what the game had there, and what it kept of ours
std::map<Key, std::map<uint32_t, Kept>> kept;
struct Seen { Key ped = {}; bool ok = false; Controls all; } seen;  // the ped read last, for this tick
Controls* now_of(const uint64_t ped[2]) {
    const Key k = {ped[0], ped[1]};
    if (seen.ped != k || !seen.ok) seen.all.clear(), seen.ped = k, seen.ok = controls_read(ped, seen.all);
    return seen.ok ? &seen.all : nullptr;
}
float* find(Controls* all, uint32_t id) {
    if (all && id) for (auto& c : *all) if (c.first == id) return &c.second;
    return nullptr;
}
const bodyshape::Control* part_named(const char* name) {
    for (const auto& c : bodyshape::kControls) if (!strcmp(c.key, name)) return &c;
    return nullptr;
}
// The game's own value of a control: the present one, unless that is still ours.
float own_of(const Key& ped, uint32_t id, float now) {
    const auto p = kept.find(ped);
    if (p == kept.end()) return now;
    const auto c = p->second.find(id);
    if (c == p->second.end()) return now;
    if (std::fabs(c->second.set - now) < 1e-3f) return c->second.own;
    p->second.erase(c);  // the game gave it a new one
    return now;
}

struct Api {
    void* context = nullptr;
    void log(void*, int, const char* text) const { host::log(text); }
    int ped_body_get(void*, const uint64_t* ped, const char* name, float* now, float* own) const {
        const auto part = part_named(name);
        Controls* all = now_of(ped);
        const float *more = part ? find(all, part->more) : nullptr, *less = part ? find(all, part->less) : nullptr;
        if (!more) return KEROSENE_NOT_FOUND;
        const Key k = {ped[0], ped[1]};
        if (now) *now = *more - (less ? *less : 0);
        if (own) *own = own_of(k, part->more, *more) - (less ? own_of(k, part->less, *less) : 0);
        return KEROSENE_OK;
    }
    int put(const uint64_t* ped, uint32_t id, float value) const {
        float* is = find(now_of(ped), id);
        if (!is) return KEROSENE_NOT_FOUND;
        const Key k = {ped[0], ped[1]};
        const float own = own_of(k, id, *is);
        if (std::fabs(*is - value) > 1e-4f) {
            if (!control_write(ped, id, value)) return KEROSENE_ERROR;
            *is = value;
        }
        kept[k][id] = {own, value};
        return KEROSENE_OK;
    }
    int ped_body_set(void*, const uint64_t* ped, const char* name, float value) const {
        const auto part = part_named(name);
        if (!part || !find(now_of(ped), part->more)) return KEROSENE_NOT_FOUND;
        const bool two = part->less && find(now_of(ped), part->less);
        const int r = put(ped, part->more, two ? std::max(value, 0.f) : value);
        return r != KEROSENE_OK || !two ? r : put(ped, part->less, std::max(-value, 0.f));
    }
    int ped_body_clear(void*, const uint64_t* ped, const char*) const {
        const auto p = kept.find({ped[0], ped[1]});
        if (p == kept.end()) return KEROSENE_OK;
        // only what is still ours: a value the game changed since is the game's already
        for (const auto& c : p->second)
            if (const float* is = find(now_of(ped), c.first)) if (std::fabs(*is - c.second.set) < 1e-3f) control_write(ped, c.first, c.second.own);
        kept.erase(p), seen.ok = false;
        return KEROSENE_OK;
    }
    // The game's new value can be just what we had set, and then looks like ours: the body it belongs to says what it is.
    void settle(const uint64_t* ped, const char* name, float game) const {
        const auto p = kept.find({ped[0], ped[1]});
        const auto part = part_named(name);
        if (p == kept.end() || !part) return;
        const bool two = part->less && find(now_of(ped), part->less);
        for (const uint32_t id : {part->more, two ? part->less : 0u}) {
            const float is = !two ? game : id == part->more ? std::max(game, 0.f) : std::max(-game, 0.f);
            const auto c = p->second.find(id);
            if (c != p->second.end() && std::fabs(c->second.set - is) < 1e-3f) c->second.own = is;
        }
    }
    // a card on the screen for some seconds (VISE::_PHONE_NOTIFY, timed: it only shows, nothing goes to the phone or the save)
    void notify(void*, const char* text) const {
        if (!strncmp(text, "Physique Levels: ", 17)) text += 17;  // the card has the name as its title
        const char* const name = "Physique Levels";
        const uint32_t id = vh::invoke<uint32_t>(0x5649534550484E31ull, uint32_t(0x50687973), name, name, text, uint32_t(0), uint64_t(0), uint32_t(12000));
        host::log(id ? "the notice was sent to the screen" : "VISE didn't show the notice");
    }
} vise_api;
}  // namespace host
