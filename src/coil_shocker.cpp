// Coil Shocker Shop - the four parts of the mod as one plugin (coil-shocker.asi).
//
// The parts are included unchanged, each in its own namespace. They get a copy of the host table in
// which only register_tick/unregister_tick differ, so VISE sees one plugin with one tick.
// All parts start or none does: a shop with only some of them would show or sell the wrong thing.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <initializer_list>
#include "vise.h"

#undef VISE_PLUGIN_EXPORT
#define VISE_PLUGIN_EXPORT  // the parts are not exported
#define vise_plugin_init part_init
#define vise_plugin_shutdown part_shutdown
#undef VISE_PLUGIN_ENTRY_LINKAGE
#define VISE_PLUGIN_ENTRY_LINKAGE
namespace part_ammo {
#include "coil_shocker_ammo.cpp"
}
namespace part_native {
#include "coil_shocker_native.cpp"
}
namespace part_owned {
#include "coil_shocker_owned.cpp"
}
namespace part_root {
#include "coil_shocker_root.cpp"
}
#undef vise_plugin_init
#undef vise_plugin_shutdown

namespace {
struct Part {
    vise_status_t(VISE_CALL* init)(const vise_host_api_v1*, vise_plugin_info_v1*);
    void(VISE_CALL* shutdown)(const vise_host_api_v1*);
    vise_tick_fn tick;
    void* user;
};
// Same order in which VISE loaded and ran the four separate files.
Part parts[] = {{part_ammo::part_init, part_ammo::part_shutdown, nullptr, nullptr},
                {part_native::part_init, part_native::part_shutdown, nullptr, nullptr},
                {part_owned::part_init, part_owned::part_shutdown, nullptr, nullptr},
                {part_root::part_init, part_root::part_shutdown, nullptr, nullptr}};
constexpr size_t kParts = sizeof(parts) / sizeof(parts[0]);
vise_host_api_v1 shared{};
vise_handle_t mainTick{};
uint32_t starting = kParts;

vise_str_view_t text(const char* s) { return {s, static_cast<uint32_t>(std::strlen(s))}; }

vise_status_t VISE_CALL addTick(void*, vise_tick_fn fn, void* user, vise_handle_t* out) {
    if (starting >= kParts || !fn || !out) return VISE_ERR_INVALID_ARG;
    parts[starting].tick = fn;
    parts[starting].user = user;
    out->id = starting + 1;
    return VISE_OK;
}
vise_status_t VISE_CALL dropTick(void*, vise_handle_t h) {
    if (!h.id || h.id > kParts) return VISE_ERR_NOT_FOUND;
    parts[h.id - 1].tick = nullptr;
    return VISE_OK;
}
void VISE_CALL tickAll(void*, double dt) {
    for (Part& p : parts)
        if (p.tick) p.tick(p.user, dt);
}
void stopParts(size_t n) {
    while (n) parts[--n].shutdown(&shared);
}

// Full path of this plugin; cut is where the file name starts.
bool ownPath(wchar_t (&path)[MAX_PATH], size_t& cut) {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&tickAll), &self)) return false;
    const DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    const wchar_t* slash = n && n < MAX_PATH ? std::wcsrchr(path, L'\\') : nullptr;
    if (!slash) return false;
    cut = static_cast<size_t>(slash + 1 - path);
    return true;
}
bool oldFilesPresent(const wchar_t* path, size_t cut) {
    for (const wchar_t* name : {L"coil-shocker-native.asi", L"coil-shocker-root.asi", L"coil-shocker-owned.asi", L"coil-shocker-ammo.asi"}) {
        wchar_t p[MAX_PATH]{};
        if (cut + std::wcslen(name) >= MAX_PATH) return false;
        std::wmemcpy(p, path, cut);
        std::wmemcpy(p + cut, name, std::wcslen(name));
        if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) return true;
    }
    return false;
}
}  // namespace

extern "C" __declspec(dllexport) vise_status_t VISE_CALL vise_plugin_init(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    // The parts check the rest. root and owned need the most: ABI 1.6 with hooks.
    if (!host || !info || host->abi_major != 1 || host->abi_minor < 6 ||
        host->size < offsetof(vise_host_api_v1, unregister_hook) + sizeof(host->unregister_hook) ||
        !host->log || !host->register_tick)
        return VISE_ERR_ABI_MISMATCH;
    info->size = sizeof(*info);
    info->abi_major = 1;
    info->abi_minor = 6;
    info->name = text("Coil Shocker Shop");
    info->version = text("0.9.0");
    info->author = text("Solilord");

    wchar_t path[MAX_PATH]{};
    size_t cut = 0;
    const bool found = ownPath(path, cut);
    if (found && oldFilesPresent(path, cut)) {
        host->log(host->ctx, VISE_LOG_WARN, text("[CoilShop] inactive: delete the old coil-shocker-native/root/owned/ammo.asi, coil-shocker.asi replaces them"));
        return VISE_ERR_ALREADY_REGISTERED;
    }

    const size_t size = host->size < sizeof(shared) ? host->size : sizeof(shared);
    std::memcpy(&shared, host, size);
    shared.size = static_cast<decltype(shared.size)>(size);
    shared.register_tick = addTick;
    shared.unregister_tick = dropTick;
    for (starting = 0; starting < kParts; starting++) {
        vise_plugin_info_v1 own{};
        const vise_status_t s = parts[starting].init(&shared, &own);
        if (s != VISE_OK) {
            stopParts(starting);
            starting = kParts;
            host->log(host->ctx, VISE_LOG_WARN, text("[CoilShop] inactive: not every part could start"));
            return s;
        }
    }
    // ammo reads <plugin name>.ini by itself, native looks for a file of its own.
    if (found) {
        if (wchar_t* dot = std::wcsrchr(path + cut, L'.'); dot && dot + 5 <= path + MAX_PATH) {
            std::wmemcpy(dot, L".ini", 5);
            const UINT p = GetPrivateProfileIntW(L"shop", L"price", 450, path);
            if (p >= 1 && p <= 10000000) part_native::price = p;
        }
    }
    const vise_status_t s = host->register_tick(host->ctx, tickAll, nullptr, &mainTick);
    if (s != VISE_OK) {
        stopParts(kParts);
        return s;
    }
    host->log(host->ctx, VISE_LOG_INFO, text("[CoilShop] Coil Shocker Shop 0.9.0 loaded, all four parts in one plugin"));
    return VISE_OK;
}
extern "C" __declspec(dllexport) void VISE_CALL vise_plugin_shutdown(const vise_host_api_v1* host) {
    if (!host) return;
    if (mainTick.id && host->unregister_tick) host->unregister_tick(host->ctx, mainTick);
    mainTick = {};
    if (shared.size) stopParts(kParts);
}
