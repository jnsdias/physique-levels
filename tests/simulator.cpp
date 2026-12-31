// The VISE version against a pretend game: the same mod code, with made-up peds, natives and body controls.
#define VISE
#include "../src/physique_levels.cpp"
std::map<host::Key, std::map<uint32_t, float>> world;
const host::Key JASON = {1, 11}, LUCIA = {2, 22};
int muscle[2] = {80, 80}, weight_now[2] = {40, 40}, writes = 0, lines = 0, bad = 0;
std::vector<std::string> said;
bool host::controls_read(const uint64_t ped[2], Controls& out) {
    auto p = world.find({ped[0], ped[1]});
    if (p == world.end()) return false;
    for (auto& c : p->second) out.push_back(c);
    return true;
}
bool host::control_write(const uint64_t ped[2], uint32_t id, float v) { ++writes; world[{ped[0], ped[1]}][id] = v; return true; }
void host::world_peds(std::vector<std::array<uint64_t, 2>>& out, const uint64_t* models) { for (auto& p : world) if (const uint64_t m = 100 + p.first[0] % 10; m == models[0] || m == models[1]) out.push_back(p.first); }
void VISE_CALL h_log(void*, vise_log_level_t, vise_str_view_t m) { said.push_back(std::string(m.data, m.len)); }
vise_status_t VISE_CALL h_native(void*, uint64_t id, vise_native_ctx_v1* c) {
    auto ped = [&](host::Key k) { c->returns[0] = k[0], c->returns[1] = k[1]; };
    if (id == PLAYER_PED_ID) ped(JASON);
    else if (id == PERS_CHARACTER) c->returns[0] = uint32_t(c->args[0]) == CHARACTER[1] ? 2 : 1;
    else if (id == PERS_PED) ped(c->args[0] == 2 ? LUCIA : JASON);
    else if (id == GET_ENTITY_MODEL) c->returns[0] = world.count({c->args[0], c->args[1]}) ? 100 + c->args[0] % 10 : 0;
    else if (id == CHAR_ID) c->returns[0] = uint32_t(c->args[0]) == CHARACTER[1];
    else if (id == ATTR_GET) c->returns[0] = uint64_t(c->args[1] == uint64_t(MUSCLE) ? muscle[c->args[0]] : weight_now[c->args[0]]);
    return VISE_OK;
}
vise_status_t VISE_CALL h_tick(void*, vise_tick_fn, void*, vise_handle_t*) { return VISE_OK; }
vise_status_t VISE_CALL h_untick(void*, vise_handle_t) { return VISE_OK; }
void dress(int who, int column) {  // what the game does: its own values
    auto& c = world[who ? LUCIA : JASON];
    c.clear();
    for (int i = 0; i < PARTS; ++i) {
        if (who && (!strcmp(PART[i], "biceps") || !strcmp(PART[i], "cleavage"))) continue;
        const auto p = host::part_named(PART[i]);
        const float v = (who ? GAME_Lucia : GAME_Jason)[column][i];
        c[p->more] = p->less ? std::max(v, 0.f) : v;
        if (p->less) c[p->less] = std::max(-v, 0.f);
    }
}
void run(double seconds) { for (double t = 0; t < seconds; t += 1 / 60.0) vise_tick(nullptr, 1 / 60.0); }
void ok(bool good, const char* what) { if (!good) ++bad; printf("%s %s\n", good ? "ok  " : "FAIL", what); }
const char* scales = "tests/scales.txt";
// Against the closed scales: every value of the file, for the level at the lightest weight.
int off_scale(int who, int level) {
    int off = 0, seen = 0;
    char want_line[16], line[4096];
    snprintf(want_line, sizeof want_line, "%s %d ", NAME[who], level);
    FILE* f = fopen(scales, "r");
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line, want_line, strlen(want_line)))
        for (char* w = strtok(line + strlen(want_line), " \r\n"); w; w = strtok(nullptr, " \r\n")) {
            char* is = strchr(w, '=');
            *is = 0;
            float now;
            host::seen.ok = false;
            if (host::vise_api.ped_body_get(nullptr, (who ? LUCIA : JASON).data(), w, &now, nullptr) != KEROSENE_OK) continue;
            ++seen, off += std::fabs(now - atof(is + 1)) > 0.006;
        }
    if (f) fclose(f);
    return seen > 30 ? off : -1;
}
int main(int argc, char** argv) {
    if (argc > 1) scales = argv[1];
    vise_host_api_v1 h = {};
    h.size = sizeof h, h.abi_major = 1, h.abi_minor = 6, h.log = h_log, h.register_tick = h_tick, h.unregister_tick = h_untick, h.invoke_native = h_native;
    vise_plugin_info_v1 info = {};
    dress(0, 6), dress(1, 6);
    const auto game = world;
    {   // the one switch of 1.0.0, left off, turns both off
        char me[MAX_PATH]; GetModuleFileNameA(nullptr, me, MAX_PATH);
        const std::string mine = std::string(me).substr(0, std::string(me).find_last_of("\\/")) + "\\PhysiqueLevels\\";
        CreateDirectoryA(mine.c_str(), nullptr); for (const char* f : {"off-Jason", "off-Lucia"}) remove((mine + f).c_str());
        if (FILE* f = fopen((mine + "off").c_str(), "w")) fclose(f);
        ok(vise_plugin_init(&h, &info) == VISE_OK && !enabled[0] && !enabled[1], "1.0.0 was off: both are off");
        want[0] = true, run(6), ok(!there(mine + "off") && there(mine + "off-Lucia") && enabled[0] && !enabled[1], "and its file gives way to the new ones");
        want[1] = true, run(1), vise_plugin_shutdown(&h), world = game, bodies.clear(), waited = 0, ready = false, page = 0, model[0] = model[1] = 0;
    }
    ok(vise_plugin_init(&h, &info) == VISE_OK, "starts");
    run(4); ok(world == game, "touches nothing in the first seconds");
    run(5); ok(off_scale(0, 3) == 0, "Jason 3 is the closed scale"); ok(off_scale(1, 3) == 0, "Lucia 3 is the closed scale");
    writes = 0; run(20); ok(writes == 0, "writes nothing while nothing changes");
    const int m[] = {40, 60, 80, 90, 100}, lean[2][5] = {{0, 4, 6, 8, 8}, {0, 4, 6, 8, 9}};
    for (int w = 0; w < 2; ++w) for (int l = 1; l <= 4 + w; ++l) {
        muscle[w] = !w && l == 4 ? 100 : m[l - 1], dress(w, lean[w][l - 1]), run(4);
        char t[64]; snprintf(t, sizeof t, "%s dressed as level %d follows", NAME[w], l); ok(off_scale(w, l) == 0, t);
    }
    for (int w = 0; w < 2; ++w) for (int l = 0; l < 4; ++l) for (int k = 1; k < 4; ++k) {
        muscle[w] = !w && l == 3 ? 100 : m[l], weight_now[w] = 40 + 20 * k, dress(w, ROW[w][l * 4 + k]), run(4);
        for (const Body& b : bodies) if (b.who == w && (b.level != l || b.weight != k || b.column != ROW[w][l * 4 + k] || (host::seen.ok = false, drifted(b, shape_of(b.ped))))) ok(false, "a heavier body"), printf("   %s %d/%d is %d/%d\n", NAME[w], l + 1, k + 1, b.level + 1, b.weight + 1);
    }
    ok(true, "24 heavier bodies tried");
    {   // from every body to every other, with the parts the game leaves as they were
        int tried = 0, wrong = 0;
        for (int w = 0; w < 2; ++w) for (int from = 0; from < 9 + w; ++from) for (int l = 0; l < 4 + w; ++l) for (int k = 0; k < 4; ++k) {
            const int to = l == 4 ? 9 : ROW[w][l * 4 + k];
            if (to == from) continue;
            dress(w, from); const auto before = world[w ? LUCIA : JASON];
            dress(w, to); auto& now = world[w ? LUCIA : JASON];
            for (int i = 0; i < PARTS; ++i) if (left_behind(i)) {
                const auto p = host::part_named(PART[i]);
                for (const uint32_t id : {p->more, p->less}) if (id && before.count(id)) now[id] = before.at(id);
            }
            muscle[w] = !w && l == 3 ? 100 : m[l], weight_now[w] = 40 + 20 * k, run(2), ++tried;
            bool good = false;
            for (const Body& b : bodies) good = good || (b.who == w && b.level == l && b.weight == k && b.column == to && b.applied && !(host::seen.ok = false, drifted(b, shape_of(b.ped))));
            if (!good && ++wrong < 6) printf("   %s body %d to %d/%d\n", NAME[w], from, l + 1, k + 1);
        }
        printf("   %d changes, %d wrong\n", tried, wrong), ok(!wrong, "every change of body, with leftovers");
        dress(0, 6), dress(1, 6), muscle[0] = muscle[1] = 80, weight_now[0] = weight_now[1] = 40, run(4), warned = false;
    }
    {   // the wardrobe: a second ped with the lead's model, and a stranger beside it
        const host::Key twin = {31, 5}, stranger = {47, 5};
        dress(0, 6), muscle[0] = 80, weight_now[0] = 40, run(2);
        const auto shaped = world[JASON];
        dress(0, 6), world[twin] = world[stranger] = world[JASON], run(2);
        ok(world[twin] == shaped, "the wardrobe's double has the same body");
        dress(0, 6); ok(world[stranger] == world[JASON], "a stranger is left alone");
        run(2), world.erase(twin), world.erase(stranger), run(1);
    }
    {   // new clothes: the game's body for one frame at most, and changing them often is no conflict with another mod
        muscle[0] = 80, weight_now[0] = 40, dress(0, 6), run(4);
        const auto shaped = world[JASON];
        int late = 0;
        for (int i = 0; i < 60; ++i) { dress(0, 6), vise_tick(nullptr, 1 / 60.0), late += world[JASON] != shaped, run(0.3 + i % 7 * 0.11); }
        ok(!late, "new clothes: shaped again in the same frame"); ok(!warned, "60 quick changes of clothes: no warning");
        const int before = writes;
        for (int i = 0; i < 1200; ++i) dress(0, 6), vise_tick(nullptr, 1 / 60.0);  // something puts it back in every frame
        printf("   %d writes in 1200 frames against something that never gives up\n", writes - before), ok(!warned, "the game's own values are no other mod");
        run(5); ok(world[JASON] == shaped, "and shaped again after it");
    }
    {   // one switch for each of them
        const host::Key twin = {32, 5};
        dress(0, 6), dress(1, 6), weight_now[0] = weight_now[1] = 40, muscle[0] = muscle[1] = 80;
        const auto bare = world;
        run(4);
        const auto both = world;
        world[twin] = bare.at(LUCIA), run(2), ok(world[twin] == both.at(LUCIA), "Lucia's double is shaped while she is on");
        want[1] = false, vise_tick(nullptr, 1 / 60.0);
        ok(world[LUCIA] == bare.at(LUCIA) && world[twin] == bare.at(LUCIA), "Lucia off: hers and her double's are the game's, at once"); ok(world[JASON] == both.at(JASON), "Jason stays shaped");
        run(5), dress(1, 6), run(2), ok(world[LUCIA] == bare.at(LUCIA), "Lucia off: left alone in new clothes"); ok(!strcmp(status, "Jason level 3, Lucia off"), "the menu says so");
        ok(there(off_file(1)) && !there(off_file(0)), "only her switch is saved as off");
        dress(0, 6), run(1), ok(world[JASON] == both.at(JASON), "Jason still follows new clothes");
        want[1] = true, want[0] = false, run(3), ok(world[LUCIA] == both.at(LUCIA) && world[JASON] == bare.at(JASON), "the other way round");
        ok(there(off_file(0)) && !there(off_file(1)), "and saved");
        want[0] = true, run(3), world.erase(twin), run(1), ok(world == both, "both on again"); ok(!there(off_file(0)) && !there(off_file(1)), "nothing saved as off");
    }
    want[0] = want[1] = false; run(1); auto plain = world; dress(0, 6), dress(1, 6); for (auto& p : plain) for (auto& c : p.second) if (world[p.first][c.first] != c.second) printf("   %llu %08X is %.4f, game %.4f\n", (unsigned long long)p.first[0], c.first, c.second, world[p.first][c.first]);
    ok(plain == world, "off: the game's values are back, exactly");
    writes = 0; run(5); ok(writes == 0, "off: writes nothing");
    want[0] = want[1] = true; run(3); ok(world != plain, "on again");
    world.erase(LUCIA); run(3); dress(1, 6), weight_now[1] = 40, muscle[1] = 80; run(4); ok(off_scale(1, 3) == 0, "Lucia gone and back");
    size_t n = said.size(); ok(!warned, "no false conflict warning");
    for (int i = 0; i < 40; ++i) { world[JASON][host::part_named("biceps")->more] = 0.33f; run(1); }
    ok(warned, "another mod moving a value again and again is noticed"); (void)n;
    dress(0, 6), dress(1, 6); muscle[0] = muscle[1] = 80; weight_now[0] = 40; run(4); vise_plugin_shutdown(&h); plain = world; dress(0, 6), dress(1, 6); ok(plain == world, "unloaded: the game's values are back");
    for (auto& s : said) if (s.find("also changes") != s.npos || s.find("refused") != s.npos) if (s.find(" 0 values") == s.npos) printf("   log: %s\n", s.c_str());
    printf("%d errors\n", bad);
    return bad;
}
