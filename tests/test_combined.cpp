// Windows test of coil-shocker.asi. Arguments: path of the .asi, scratch folder. Does not start the game.
#include "coil_shocker.cpp"
#include <string>
#include <vector>
static std::vector<std::string> L;
static vise_tick_fn T; static int ticks, drops; static int32_t hooksOn = 1; static uint64_t image = 1;
static void VISE_CALL lg(void*, vise_log_level_t, vise_str_view_t s) { L.emplace_back(s.data, s.len); }
static vise_status_t VISE_CALL rt(void*, vise_tick_fn f, void*, vise_handle_t* h) { T = f; ticks++; h->id = 77; return VISE_OK; }
static vise_status_t VISE_CALL ut(void*, vise_handle_t h) { if (h.id == 77) drops++; return VISE_OK; }
static vise_status_t VISE_CALL qc(void*, vise_str_view_t, int32_t* o) { *o = hooksOn; return VISE_OK; }
static vise_status_t VISE_CALL nat(void*, uint64_t, vise_native_ctx_v1*) { return VISE_ERR_UNAVAILABLE; }
static vise_status_t VISE_CALL ti(void*, vise_target_image_info_v1* i) { i->image_size = image; i->base_address = 0x10000; return VISE_OK; }
static vise_status_t VISE_CALL rh(void*, const vise_hook_desc_v1*, vise_handle_t*) { return VISE_ERR_UNAVAILABLE; }
static vise_status_t VISE_CALL uh(void*, vise_handle_t) { return VISE_OK; }
static int has(const char* s) { int n = 0; for (auto& l : L) n += l.find(s) != std::string::npos; return n; }
#define C(x) do { if (!(x)) { printf("FAIL %d %s\n", __LINE__, #x); for (auto& l : L) puts(l.c_str()); return 1; } } while (0)
static void put(const std::string& p, const char* t) { FILE* f = nullptr; if (!fopen_s(&f, p.c_str(), "wb") && f) { fputs(t, f); fclose(f); } }
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    vise_host_api_v1 H{};
    H.size = sizeof(H); H.abi_major = 1; H.abi_minor = 6;
    H.log = lg; H.register_tick = rt; H.unregister_tick = ut; H.query_capability = qc;
    H.invoke_native = nat; H.target_image = ti; H.register_hook = rh; H.unregister_hook = uh;
    vise_plugin_info_v1 I{};
    // This program includes the plugin: its .ini is <this program>.ini.
    char me[MAX_PATH]{}; GetModuleFileNameA(nullptr, me, MAX_PATH);
    std::string ini(me); ini.replace(ini.rfind('.'), std::string::npos, ".ini");
    put(ini, "[shop]\r\nprice=777\r\n[ammo]\r\npack=5\r\nprice=30\r\nmax=48\r\n");
    hooksOn = 0;  // one part cannot start: none may stay
    C(vise_plugin_init(&H, &I) != VISE_OK && ticks == 0 && has("not every part could start") == 1);
    for (auto& p : parts) C(!p.tick);
    hooksOn = 1; L.clear();
    part_ammo::stopped = false;  // set by the shutdown above; a real plugin is loaded fresh
    C(vise_plugin_init(&H, &I) == VISE_OK && ticks == 1);
    for (auto& p : parts) C(p.tick);
    C(part_native::price == 777 && part_ammo::pack == 5 && part_ammo::price == 30 && part_ammo::maxAmmo == 48);
    vise_plugin_shutdown(&H); C(drops == 1);
    for (auto& p : parts) C(!p.tick);
    DeleteFileA(ini.c_str());

    // The real file, in a folder of its own.
    const std::string dir = std::string(argv[2]) + "\\", dll = dir + "coil-shocker.asi", old = dir + "coil-shocker-root.asi";
    C(CopyFileA(argv[1], dll.c_str(), FALSE));
    HMODULE m = LoadLibraryA(dll.c_str()); C(m);
    auto init = reinterpret_cast<decltype(&vise_plugin_init)>(GetProcAddress(m, "vise_plugin_init"));
    auto down = reinterpret_cast<decltype(&vise_plugin_shutdown)>(GetProcAddress(m, "vise_plugin_shutdown"));
    C(init && down && !GetProcAddress(m, "part_init"));
    ticks = drops = 0; L.clear(); put(old, "x");
    C(init(&H, &I) != VISE_OK && ticks == 0 && has("delete the old") == 1 && L.size() == 1);
    DeleteFileA(old.c_str()); L.clear();
    C(init(&H, &I) == VISE_OK && ticks == 1 && has("loaded") == 5);
    L.clear(); T(nullptr, 0.016);  // foreign game build: every part must run once and give up
    C(has("[CoilAmmo] stopped") == 1 && has("[CoilShockerNative] unsupported") == 1 && has("[CoilShopOwned] inactive") == 1 && has("[CoilShopRoot] inactive") == 1);
    L.clear(); for (int i = 0; i < 1000; i++) T(nullptr, 0.016); C(L.empty());
    down(&H); C(drops == 1);
    FreeLibrary(m); DeleteFileA(dll.c_str());
    puts("ALL OK");
}
