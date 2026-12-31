// VISE's side: the plugin's start and end, its tick, and its page under Extensions in VISE Menu.
#include <cstddef>
namespace {
// vise-menu's extension table, its first version (sdk/examples/custom_menu_plugin.cpp).
struct MenuExt {
    uint32_t size;
    uint16_t major, minor;
    vise_status_t(VISE_CALL* submenu)(const char*, const char*, const char*, uint64_t*);
    vise_status_t(VISE_CALL* submenu_off)(uint64_t);
    void* action;
    vise_status_t(VISE_CALL* toggle)(const char*, const char*, const char*, int32_t, void(VISE_CALL*)(void*, int32_t), void*, uint64_t*);
    vise_status_t(VISE_CALL* item_off)(uint64_t);
    void* set_toggle;
};
vise_handle_t tick_handle = {};
std::atomic<bool> want[2] = {{true}, {true}};
std::string folder_path;
uint64_t page = 0, item[2] = {};
DWORD game_thread = 0;
bool ready = false, stopped = false;
double waited = 0;
std::string off_file(int who) { return folder_path + "off-" + NAME[who]; }
bool there(const std::string& file) { FILE* f = fopen(file.c_str(), "r"); return f && !fclose(f); }
void save_switches() {  // an empty file for each of them, there only while the switch is off
    for (int w = 0; w < 2; ++w) {
        if (enabled[w]) { remove(off_file(w).c_str()); continue; }
        CreateDirectoryA(folder_path.c_str(), nullptr);
        if (FILE* f = fopen(off_file(w).c_str(), "w")) fclose(f);
    }
    remove((folder_path + "off").c_str());  // 1.0.0 had one for both
}
void VISE_CALL on_menu(void* user, int32_t on) { want[*static_cast<int*>(user)] = on != 0; }  // on the menu's thread: the tick does the rest
const MenuExt* menu() {
    const HMODULE m = GetModuleHandleW(L"vise-menu.asi");
    const auto get = m ? reinterpret_cast<const MenuExt*(VISE_CALL*)()>(reinterpret_cast<void*>(GetProcAddress(m, "vise_menu_get_ext_v1"))) : nullptr;
    const MenuExt* e = get ? get() : nullptr;
    return e && e->major == 1 && e->size >= sizeof(MenuExt) ? e : nullptr;
}
void menu_add() {
    const MenuExt* e = page ? nullptr : menu();
    if (!e || e->submenu("physique_levels", "Physique Levels", "Each strength level of Jason and Lucia shows more in the body. Looks only.", &page) != VISE_OK) return;
    for (int w = 0; w < 2; ++w)
        e->toggle("physique_levels", (std::string("Clearer Levels: ") + NAME[w]).c_str(), "Off: the game's own body. Don't use it with other mods that change bodies.", want[w], on_menu, &WHO[w], &item[w]);
}
void VISE_CALL vise_tick(void*, double dt) {
    game_thread = GetCurrentThreadId();
    if (stopped) return;
    waited += dt;
    if (!ready) {
        if (waited < 5) return;
        std::string why;
        if (!host::locate(why)) { stopped = true, log(("off: " + why).c_str()); return; }
        ready = true, waited = 0, log("ready");
    }
    if (waited > 2) waited = 0, menu_add();
    for (int w = 0; w < 2; ++w) if (const bool on = want[w]; on != enabled[w]) on_enabled(&WHO[w], on), save_switches();
    static std::string shown;
    on_tick(nullptr, dt);
    if (shown != status) shown = status, log(status);
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* h, vise_plugin_info_v1* info) {
    if (!h || h->abi_major != 1 || !info || h->size < offsetof(vise_host_api_v1, invoke_native) + sizeof(h->invoke_native)) return VISE_ERR_ABI_MISMATCH;
    info->size = sizeof *info, info->abi_major = 1, info->abi_minor = 1;
    info->name = {"Physique Levels", 15}, info->version = {MOD_VERSION, sizeof MOD_VERSION - 1}, info->author = {"jnsdias", 7};
    host::vise = h;
    char path[MAX_PATH] = "";
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const char*>(&tick_handle), &self);
    GetModuleFileNameA(self, path, MAX_PATH);
    folder_path = path, folder_path = folder_path.substr(0, folder_path.find_last_of("\\/")) + "\\PhysiqueLevels\\";
    for (int w = 0; w < 2; ++w) if (there(folder_path + "off") || there(off_file(w))) want[w] = enabled[w] = false;
    for (int i = 0; i < PARTS; ++i) {
        const auto c = host::part_named(PART[i]);
        if (!c) return VISE_ERR_INVALID_ARG;
        low[i] = c->less ? -1 : bodyshape::kCtlMin, high[i] = bodyshape::kCtlMax;
    }
    return h->register_tick(h->ctx, vise_tick, nullptr, &tick_handle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* h) {
    if (!host::vise) return;
    if (h && h->unregister_tick) h->unregister_tick(h->ctx, tick_handle);
    if (GetCurrentThreadId() == game_thread) for (Body& b : bodies) give_back(b);  // natives only work there
    if (const MenuExt* e = page ? menu() : nullptr) e->item_off(item[0]), e->item_off(item[1]), e->submenu_off(page);
    host::vise = nullptr;
}
