// Coil Shocker Shop Owned v0.1.0 - companion of coil-shocker-root v0.1.0 (GTA VI 1.0.2.1).
//
// The gun shop shows a weapon as owned when it finds the weapon's root component INSIDE the owned
// weapon (shared func_68B84E). The Coil Shocker has no root component: the search then runs with
// item 0 in the "no slot" A1212100 and finds nothing, so the row falls back to "sold out".
//
// This plugin answers exactly that search, and only for a Coil Shocker that is in the inventory:
// one entry holding the item the game searches for (its own root answer). The row gets its "owned"
// bit (128), which the shop's row code puts before "locked" (256).
// The entry has a guid of its own that no real item has, and the "in use" question for that guid is
// answered yes, as for a pistol's root component. Every shop path asks that first and then has no
// reason to order a change of the component. Nothing is written to inventory or save here.
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "vise.h"

namespace {
constexpr uint32_t kCoil = 0xF591E1D5, kNoSlot = 0xA1212100;
constexpr uint64_t kCountRva = 0x03E8A0D0, kItemRva = 0x03E8A130, kGetRva = 0x03E8A4B0,
                   kInUseRva = 0x03E8A6A0, kRootRva = 0x04A82A90;
constexpr uint64_t kEntryGuid[2] = {0x4C494F4350414853ull, 0x4B434F484F4F5452ull};
constexpr uint64_t kImageSize = 184995840;
constexpr uint32_t kImageStamp = 0x6AF783D4;
constexpr size_t kHead = 15;
constexpr uint8_t kCountHead[kHead] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x38};
constexpr uint8_t kItemHead[kHead] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x46};
constexpr uint8_t kGetHead[kHead] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x39};
constexpr uint8_t kInUseHead[kHead] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x35};

// Script call frame the game hands to a native handler. ret may be the same memory as args.
struct Frame { const uint64_t* args; uint64_t* ret; int32_t argc; };
using Handler = void (*)(Frame*);
// What the inventory natives fill in (InventoryItemData, 64 bytes).
struct ItemData { uint64_t guid[2]; uint32_t item; uint8_t parent[16]; uint32_t slot, equipped, pad; uint64_t f30; uint32_t quantity, f3C; };
static_assert(sizeof(ItemData) == 64 && offsetof(ItemData, item) == 0x10 && offsetof(ItemData, slot) == 0x24 && offsetof(ItemData, quantity) == 0x38);

const vise_host_api_v1* api = nullptr;
vise_handle_t tickHandle{}, countHook{}, itemHook{}, inUseHook{};
Handler countOriginal = nullptr, itemOriginal = nullptr, inUseOriginal = nullptr, getItem = nullptr, getRoot = nullptr;
std::atomic<bool> active{false};
std::atomic<uint32_t> answered{0};
bool inUseHooked = false, itemHooked = false, countHooked = false, stopped = false, announced = false;
double wait = 0;

vise_str_view_t sv(const char* s) { return {s, std::strlen(s)}; }
void log(const char* s, vise_log_level_t level = VISE_LOG_INFO) { api->log(api->ctx, level, sv(s)); }

bool isCoil(uint64_t inventory, uint64_t guid) {
    if (!guid) return false;
    alignas(16) uint8_t out[128]{};
    const uint64_t a[4] = {inventory, guid, reinterpret_cast<uintptr_t>(out), 0};
    uint64_t r[4]{};
    Frame f{a, r, 4};
    getItem(&f);
    uint32_t item = 0;
    std::memcpy(&item, out + offsetof(ItemData, item), sizeof(item));
    return (r[0] & 0xff) && item == kCoil;
}

// What the shop compares the entry with. Goes through coil-shocker-root's hook when that is active.
uint32_t coilRoot() {
    const uint64_t a[1] = {kCoil};
    uint64_t r[4]{};
    Frame f{a, r, 1};
    getRoot(&f);
    return static_cast<uint32_t>(r[0]);
}

void inUseDetour(Frame* f) {
    if (f && f->args && f->ret && f->argc >= 2 && f->args[1]) {
        uint64_t guid[2];
        std::memcpy(guid, reinterpret_cast<const void*>(static_cast<uintptr_t>(f->args[1])), sizeof(guid));
        if (guid[0] == kEntryGuid[0] && guid[1] == kEntryGuid[1]) {
            f->ret[0] = 1;
            return;
        }
    }
    inUseOriginal(f);
}

void countDetour(Frame* f) {
    const bool ours = f && f->args && f->ret && f->argc >= 3 && static_cast<uint32_t>(f->args[2]) == kNoSlot;
    const uint64_t inventory = ours ? f->args[0] : 0, guid = ours ? f->args[1] : 0;
    countOriginal(f);
    if (ours && active.load(std::memory_order_relaxed) && static_cast<uint32_t>(f->ret[0]) == 0 && isCoil(inventory, guid)) {
        f->ret[0] = 1;
        answered.fetch_add(1, std::memory_order_relaxed);
    }
}

void itemDetour(Frame* f) {
    const bool ours = f && f->args && f->ret && f->argc >= 5 && static_cast<uint32_t>(f->args[2]) == kNoSlot &&
                      static_cast<uint32_t>(f->args[3]) == 0 && f->args[4];
    const uint64_t inventory = ours ? f->args[0] : 0, guid = ours ? f->args[1] : 0, out = ours ? f->args[4] : 0;
    itemOriginal(f);
    if (ours && active.load(std::memory_order_relaxed) && !(f->ret[0] & 0xff) && isCoil(inventory, guid)) {
        ItemData d{};
        std::memcpy(d.guid, kEntryGuid, sizeof(d.guid));
        d.item = coilRoot();
        d.slot = kNoSlot;
        d.quantity = 1;
        std::memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(out)), &d, sizeof(d));
        f->ret[0] = 1;
    }
}

void refuse(const char* why) {
    active = false;
    if (countHooked && api->unregister_hook(api->ctx, countHook) == VISE_OK) countHooked = false;
    if (itemHooked && api->unregister_hook(api->ctx, itemHook) == VISE_OK) itemHooked = false;
    if (inUseHooked && api->unregister_hook(api->ctx, inUseHook) == VISE_OK) inUseHooked = false;
    char m[220];
    std::snprintf(m, sizeof(m), "[CoilShopOwned] inactive, nothing changed: %s", why);
    log(m, VISE_LOG_WARN);
    stopped = true;
}

// true when the hook is in place; false means retry later or refused
bool hook(uint64_t rva, const uint8_t* head, Handler detour, Handler* original, vise_handle_t* handle, bool& done) {
    if (done) return true;
    vise_hook_desc_v1 d{};
    d.size = sizeof(d);
    d.target_rva = rva;
    d.detour = reinterpret_cast<void*>(detour);
    d.original = reinterpret_cast<void**>(original);
    d.expected = head;
    d.expected_len = kHead;
    const vise_status_t s = api->register_hook(api->ctx, &d, handle);
    if (s == VISE_ERR_UNAVAILABLE) return false;
    if (s != VISE_OK) { refuse(vise_status_name(s)); return false; }
    return done = true;
}

void install() {
    vise_target_image_info_v1 img{};
    img.size = sizeof(img);
    if (api->target_image(api->ctx, &img) != VISE_OK || !img.base_address) return;  // not matched yet
    if (img.image_size != kImageSize || img.coff_timestamp != kImageStamp) return refuse("other game build");
    const auto get = static_cast<uintptr_t>(img.base_address + kGetRva);
    if (std::memcmp(reinterpret_cast<const void*>(get), kGetHead, kHead)) return refuse("item native looks different");
    if (!getItem) getItem = reinterpret_cast<Handler>(get);
    getRoot = reinterpret_cast<Handler>(static_cast<uintptr_t>(img.base_address + kRootRva));
    // Count last: once it says 1, the entry and its "in use" answer must be there.
    if (!hook(kInUseRva, kInUseHead, inUseDetour, &inUseOriginal, &inUseHook, inUseHooked)) return;
    if (!hook(kItemRva, kItemHead, itemDetour, &itemOriginal, &itemHook, itemHooked)) return;
    if (!hook(kCountRva, kCountHead, countDetour, &countOriginal, &countHook, countHooked)) return;
    active = true;
    log("[CoilShopOwned] ready");
}

void VISE_CALL tick(void*, double dt) {
    if (stopped || announced) return;
    wait -= dt;
    if (wait > 0) return;
    wait = 1.0;
    if (!active) return install();
    if (answered.load(std::memory_order_relaxed)) {
        log("[CoilShopOwned] the game looked for the owned Coil Shocker's root component and was told it is there");
        announced = true;
    }
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1 || host->abi_minor < 6 ||
        host->size < offsetof(vise_host_api_v1, unregister_hook) + sizeof(host->unregister_hook) ||
        !host->target_image || !host->register_hook || !host->unregister_hook || !host->register_tick)
        return VISE_ERR_ABI_MISMATCH;
    api = host;
    info->size = sizeof(*info);
    info->abi_major = 1;
    info->abi_minor = 6;
    info->name = sv("Coil Shocker Shop Owned");
    info->version = sv("0.1.0");
    info->author = sv("Local mod");
    int32_t hooks = 0;
    host->query_capability(host->ctx, sv("hooks"), &hooks);
    if (!hooks) {
        log("[CoilShopOwned] VISE reports no hooks capability; inactive", VISE_LOG_WARN);
        return VISE_ERR_NOT_SUPPORTED;
    }
    log("[CoilShopOwned] loaded v0.1.0");
    return host->register_tick(host->ctx, tick, nullptr, &tickHandle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    active = false;
    if (tickHandle.id && host->unregister_tick) host->unregister_tick(host->ctx, tickHandle);
}
