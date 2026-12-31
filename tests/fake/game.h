// The pretend game's side, instead of src/game.h.
#pragma once

namespace host {
using Controls = std::vector<std::pair<uint32_t, float>>;
bool locate(std::string&) { return true; }
bool controls_read(const uint64_t ped[2], Controls& out);
bool control_write(const uint64_t ped[2], uint32_t id, float value);
void world_peds(std::vector<std::array<uint64_t, 2>>& out, const uint64_t* models);
}  // namespace host
