// Coil Shocker Shop Root v0.1.0 - companion of coil-shocker-native v0.3.0 (GTA VI 1.0.2.1).
//
// The gun shop never asks about a new weapon itself. It asks native 0x2E5B68EBD9A750A6 for the
// weapon's root component and checks THAT: UNLOCK_IS_UNLOCKED(root) in shared func_71BFC6 and the
// purchase status of root in func_71B9E0, func_95FC19 and func_9604A5. The Coil Shocker has no root
// component, the native answers 0, both checks fail, and the shop shows "sold out".
// The purchase itself (func_796699) already buys the weapon hash, not the root.
//
// So: while the player does not own the Coil Shocker, answer with the Coil Shocker's own hash.
// Once owned the original answer 0 is back, so it cannot be paid for twice.
// No game data, inventory, money or save is written here.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "vise.h"

namespace {
constexpr uint32_t kCoil = 0xF591E1D5, kPistol = 0xA0F6D6A7, kPistolRoot = 0xB4728725;
constexpr uint32_t kW10 = 0x241C85A2, kW10Root = 0xD01BFE8C;
constexpr uint64_t kRootNative = 0x2E5B68EBD9A750A6ull, kRootHandlerRva = 0x04A82A90;
constexpr uint64_t kUnlocked = 0x49FBF18A3B499F38ull, kPlayerPed = 0x6471F11FF69D8A77ull,
                   kHasWeapon = 0x770BD74372134FD0ull;
constexpr uint64_t kImageSize = 184995840;
constexpr uint32_t kImageStamp = 0x6AF783D4;

// Script call frame the game hands to a native handler.
struct Frame { const uint64_t* args; uint64_t* ret; int32_t argc; };
using Handler = void (*)(Frame*);

const vise_host_api_v1* api = nullptr;
vise_handle_t tickHandle{}, hookHandle{};
Handler original = nullptr;
std::atomic<bool> active{false};
std::atomic<uint32_t> answered{0};
uint64_t coilCell = kCoil;
bool hooked = false, stopped = false, announced = false;
int owned = -1;  // -1 unknown, 0 no, 1 yes
double wait = 0;

vise_str_view_t sv(const char* s) { return {s, std::strlen(s)}; }
void log(const char* s, vise_log_level_t level = VISE_LOG_INFO) { api->log(api->ctx, level, sv(s)); }

void detour(Frame* f) {
    const uint32_t key = (f && f->args && f->argc > 0) ? static_cast<uint32_t>(f->args[0]) : 0;
    original(f);
    if (key == kCoil && active.load(std::memory_order_relaxed) && f->ret &&
        static_cast<uint32_t>(f->ret[0]) == 0) {
        f->ret[0] = coilCell;
        answered.fetch_add(1, std::memory_order_relaxed);
    }
}

bool call(uint64_t hash, const uint64_t* args, uint32_t n, uint64_t* ret, uint32_t want) {
    vise_native_ctx_v1 c{};
    c.size = sizeof(c);
    c.arg_count = n;
    for (uint32_t i = 0; i < n; i++) c.args[i] = args[i];
    if (api->invoke_native(api->ctx, hash, &c) != VISE_OK || c.return_count < want) return false;
    for (uint32_t i = 0; i < want; i++) ret[i] = c.returns[i];
    return true;
}
bool root(uint32_t weapon, uint64_t& out) {
    const uint64_t a[1] = {weapon};
    return call(kRootNative, a, 1, &out, 1);
}
// 1 owned, 0 not owned, -1 cannot tell.
int ownsCoil() {
    uint64_t ped[2]{}, r = 0;
    if (!call(kPlayerPed, nullptr, 0, ped, 2) || (!ped[0] && !ped[1])) return -1;
    const uint64_t a[5] = {ped[0], ped[1], kCoil, 0, 0};
    if (!call(kHasWeapon, a, 5, &r, 1)) return -1;
    return (r & 0xff) ? 1 : 0;
}
void refuse(const char* why) {
    active = false;
    if (hooked && api->unregister_hook(api->ctx, hookHandle) == VISE_OK) hooked = false;
    char m[220];
    std::snprintf(m, sizeof(m), "[CoilShopRoot] inactive, nothing changed: %s", why);
    log(m, VISE_LOG_WARN);
    stopped = true;
}

void install() {
    vise_target_image_info_v1 img{};
    img.size = sizeof(img);
    if (api->target_image(api->ctx, &img) != VISE_OK) return;  // not matched yet
    if (img.image_size != kImageSize || img.coff_timestamp != kImageStamp || !img.base_address)
        return refuse("other game build");
    // Wait until the shop plugin has unlocked the item, then prove the native is the one we mean.
    uint64_t u = 0, p = 0, w = 0, c = 0;
    const uint64_t k[2] = {kCoil, 0};
    if (!call(kUnlocked, k, 2, &u, 1) || !(u & 0xff)) return;
    if (!root(kPistol, p) || !root(kW10, w) || !root(kCoil, c)) return;
    if (static_cast<uint32_t>(p) != kPistolRoot || static_cast<uint32_t>(w) != kW10Root)
        return refuse("root native answers differently for the reference weapons");
    if (static_cast<uint32_t>(c)) return refuse("the Coil Shocker already has a root component");
    coilCell = (p >> 32) ? (0xFFFFFFFF00000000ull | kCoil) : uint64_t{kCoil};

    // A handler starts by checking its argument count: cmp dword ptr [rcx+10h],0 = 83 79 10 00.
    uint8_t head[24];
    std::memcpy(head, reinterpret_cast<const void*>(static_cast<uintptr_t>(img.base_address + kRootHandlerRva)), sizeof(head));
    bool shape = false;
    for (size_t i = 0; i + 4 <= sizeof(head); i++)
        if (head[i] == 0x83 && head[i + 1] == 0x79 && head[i + 2] == 0x10 && head[i + 3] == 0x00) shape = true;
    if (!shape) {
        char m[160];
        int n = std::snprintf(m, sizeof(m), "[CoilShopRoot] handler bytes:");
        for (uint8_t b : head) n += std::snprintf(m + n, sizeof(m) - static_cast<size_t>(n), " %02X", b);
        log(m, VISE_LOG_WARN);
        return refuse("handler does not look like a native handler");
    }
    vise_hook_desc_v1 d{};
    d.size = sizeof(d);
    d.target_rva = kRootHandlerRva;
    d.detour = reinterpret_cast<void*>(&detour);
    d.original = reinterpret_cast<void**>(&original);
    d.expected = head;
    d.expected_len = sizeof(head);
    const vise_status_t s = api->register_hook(api->ctx, &d, &hookHandle);
    if (s == VISE_ERR_UNAVAILABLE) return;  // the host says: retry
    if (s != VISE_OK) return refuse(vise_status_name(s));
    hooked = true;

    // Self test through the game's own handler: only the Coil Shocker may change.
    active = true;
    const bool ok = root(kCoil, c) && root(kPistol, p) && root(kW10, w);
    active = false;
    if (!ok || static_cast<uint32_t>(c) != kCoil || static_cast<uint32_t>(p) != kPistolRoot ||
        static_cast<uint32_t>(w) != kW10Root)
        return refuse("self test failed");
    if (!root(kCoil, c) || static_cast<uint32_t>(c)) return refuse("self test could not switch off");
    answered = 0;
    log("[CoilShopRoot] ready: self test passed, reference weapons unchanged");
}

void VISE_CALL tick(void*, double dt) {
    if (stopped) return;
    wait -= dt;
    if (wait > 0) return;
    if (!hooked) {
        wait = 2.0;
        install();
        return;
    }
    wait = 0.25;
    const int now = ownsCoil();
    active = now == 0;
    if (now != owned && now >= 0) {
        log(now ? "[CoilShopRoot] player owns the Coil Shocker: shop answer back to original"
                : "[CoilShopRoot] player does not own the Coil Shocker: shop may sell it");
    }
    if (now >= 0) owned = now;
    if (!announced && answered.load(std::memory_order_relaxed)) {
        log("[CoilShopRoot] the game asked for the Coil Shocker's root component and got the weapon itself");
        announced = true;
    }
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1 || host->abi_minor < 6 ||
        host->size < offsetof(vise_host_api_v1, unregister_hook) + sizeof(host->unregister_hook) ||
        !host->invoke_native || !host->target_image || !host->register_hook || !host->unregister_hook)
        return VISE_ERR_ABI_MISMATCH;
    api = host;
    info->size = sizeof(*info);
    info->abi_major = 1;
    info->abi_minor = 6;
    info->name = sv("Coil Shocker Shop Root");
    info->version = sv("0.1.0");
    info->author = sv("Local mod");
    int32_t hooks = 0;
    host->query_capability(host->ctx, sv("hooks"), &hooks);
    if (!hooks) {
        log("[CoilShopRoot] VISE reports no hooks capability; inactive", VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    log("[CoilShopRoot] loaded v0.1.0");
    return host->register_tick(host->ctx, tick, nullptr, &tickHandle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    active = false;
    if (tickHandle.id && host->unregister_tick) host->unregister_tick(host->ctx, tickHandle);
}
