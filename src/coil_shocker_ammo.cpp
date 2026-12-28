// Coil Shocker Ammo v0.3.2 - companion of coil-shocker-native v0.3.0 and coil-shocker-root v0.1.0.
//
// The Coil Shocker's ammo item exists in the game (ammo_special_stun, carry limit 12) but has no
// acquire costs and is in no shop. When a gun shop sells a weapon, shared func_796054 adds
// 3 * (pack size of the ammo's shop price); without a price that is 0, hence "0/0".
//
// This plugin gives the ammo the same two cost entries revolver ammo has (free 3B79583B and shop
// C96FEC6B, pack 4) and lists it beside revolver ammo in the gun shop. The game then adds ammo
// to a new Coil Shocker and sells refills itself. No save file is touched.
//
// v0.2.0: the carry limit is one number in the ammo's item record (slot B0117842, stock value 12).
// The game and the shop read it live, so it is raised there (ini: max, default 36).
//
// v0.3.0: the shop's row of the Coil Shocker names the pistols' customization page. The weapon has
// no parts, so that page is empty; the row now names none and the shop does not open it.
//
// v0.3.1: this plugin never gives ammo itself. Its old fallback could not tell a purchase from a
// loaded save. The ammo of a new weapon comes from the shop alone.
//
// v0.3.2: the shop asks for 3 * (shop pack) = 12 at the free cost, and amounts count in packs of that
// cost: 12 * 4 = 48, cut to the carry limit, so a new Coil Shocker came with 36. The free pack is now 1.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "vise.h"

namespace {
constexpr uint32_t kCoil = 0xF591E1D5, kTemplate = 0x64356159 /* ammo_revolver */;
constexpr uint32_t kCostFree = 0x3B79583B, kCostShop = 0xC96FEC6B, kCash = 0x7C407083;
constexpr uint32_t kGunSet = 0x15812A9B, kAmmoNode = 0x2F9051DA, kItemTag = 0xD3B360C4,
                   kPistolNode = 0xF9E83DE3, kPistolPage = 0xF7B7206A;
constexpr uint64_t kImageSize = 184995840;
constexpr uint32_t kImageStamp = 0x6AF783D4;
constexpr uintptr_t kCostDb = 0x0ABB9AA8, kMenuDb = 0x0ABB8E50, kUnlockDb = 0x0A922F90, kAlloc = 0x04D9C140, kItemDb = 0x0ABB75A0;
constexpr uint32_t kAmmoSlot = 0xB0117842, kStockMax = 12;
constexpr uint8_t kUnlockMask = 0x0E;

constexpr uint64_t N_AMMO_OF = 0x70CEED7D1368EFE5ull, N_INFO = 0x4023EC4D016F5443ull,
    N_COSTS = 0x6D2FBEBBFE02252Cull, N_VISIBLE = 0x8A50F6947A775EB4ull, N_UNLOCKED = 0x49FBF18A3B499F38ull,
    N_FORSALE = 0xF79734D90E203BC7ull, N_LISTED = 0xD790C2F4B1F419C5ull, N_LABEL = 0x8BA6C1B45C849525ull,
    N_TEXT_SET = 0x5649534554585354ull, N_PED = 0x6471F11FF69D8A77ull, N_HAS = 0x770BD74372134FD0ull,
    N_AMMO = 0xAA86B93EC62DDFCEull,
    N_SLOT_MAX = 0x1D895AB517F1AF41ull, N_MAX_AMMO = 0x8CB2BC12796D1755ull, N_CLIP = 0x15769D055C723003ull;

struct Header { uintptr_t ptr; uint16_t count, cap; uint32_t rest; };
struct Cost { uint32_t key, pad; uint64_t a, b; Header variants; };
struct Variant { uint32_t id, pack, kind, pad; Header currencies, unlocks; };
struct Currency { uint32_t id, amount; };
struct SourceRow { uint32_t key, node; };
struct MenuRow { uint32_t key, tag, flags, presentation, other, group; };
struct SlotLimit { int64_t max; uint32_t slot, pad; };
struct UnlockRow { uint32_t key, pad; uintptr_t value; };
struct UnlockTable { uint32_t slots, count; uintptr_t rows; };
static_assert(sizeof(Header) == 16 && sizeof(Cost) == 0x28 && sizeof(Variant) == 0x30 && sizeof(MenuRow) == 24 && sizeof(SlotLimit) == 16);

const vise_host_api_v1* api = nullptr;
vise_handle_t tickHandle{};
uintptr_t base = 0;
uint32_t pack = 4, price = 20, maxAmmo = 36, ammo = 0;
char label[64] = "Elektroschocker-Kartuschen";
bool stopped = false, textDone = false, waitLogged = false;
bool limitOff = false;
uintptr_t pageDoneDb = 0, costDoneDb = 0, menuDoneDb = 0, limitDoneDb = 0;
double wait = 0;
int owned = -1, lastAmmo = -1;
uint64_t lastPed[2]{};

#ifdef _WIN32
bool rdraw(uintptr_t p, void* o, size_t n) {
    SIZE_T g = 0;
    return p >= 0x10000 && p < 0x7FFFFFFFFFFFull && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(p), o, n, &g) && g == n;
}
bool wrraw(uintptr_t p, const void* v, size_t n) {
    SIZE_T g = 0;
    return p >= 0x10000 && WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(p), v, n, &g) && g == n;
}
#else
bool rdraw(uintptr_t p, void* o, size_t n);
bool wrraw(uintptr_t p, const void* v, size_t n);
#endif
template <class T> bool rd(uintptr_t p, T& o) { return rdraw(p, &o, sizeof(T)); }
template <class T> bool wr(uintptr_t p, const T& v) { return wrraw(p, &v, sizeof(T)); }

vise_str_view_t sv(const char* s) { return {s, std::strlen(s)}; }
template <class... A> void log(vise_log_level_t lv, const char* f, A... a) {
    char m[300];
    const int n = std::snprintf(m, sizeof(m), "[CoilAmmo] ");
    std::snprintf(m + n, sizeof(m) - static_cast<size_t>(n), f, a...);
    api->log(api->ctx, lv, sv(m));
}
void refuse(const char* why) {
    log(VISE_LOG_WARN, "stopped: %s", why);
    stopped = true;
}

bool call(uint64_t h, const uint64_t* a, uint32_t n, uint64_t* r, uint32_t want) {
    vise_native_ctx_v1 c{};
    c.size = sizeof(c);
    c.arg_count = n;
    for (uint32_t i = 0; i < n; i++) c.args[i] = a[i];
    if (api->invoke_native(api->ctx, h, &c) != VISE_OK || c.return_count < want) return false;
    for (uint32_t i = 0; i < want; i++) r[i] = c.returns[i];
    return true;
}
bool ask(uint64_t h, uint32_t key, uint64_t& r) {
    const uint64_t a[2] = {key, 0};
    return call(h, a, 2, &r, 1);
}
bool yes(uint64_t h, uint32_t key) {
    uint64_t r = 0;
    return ask(h, key, r) && (r & 0xff);
}

uintptr_t gameAlloc(size_t bytes) {
    static const uint8_t want[10] = {0x48, 0x89, 0xC8, 0x48, 0x89, 0xD1, 0x48, 0x89, 0xC2, 0xE9};
    uint8_t got[10]{};
    if (!rd(base + kAlloc, got) || std::memcmp(got, want, sizeof(got))) return 0;
    using Fn = void* (*)(uint64_t, uint64_t);
    return reinterpret_cast<uintptr_t>(reinterpret_cast<Fn>(base + kAlloc)(16, bytes));
}
// Longer array in place of a shorter one: pointer first, then count, so a reader in between sees
// either the old array or the new one with the old count. Both are valid.
bool publish(uintptr_t slot, uintptr_t db, uintptr_t field, const Header& old, uintptr_t fresh, uint16_t n) {
    uintptr_t now = 0;
    Header h{};
    if (!rd(slot, now) || now != db || !rd(field, h) || std::memcmp(&h, &old, sizeof(h))) return false;
    const uint16_t counts[2] = {n, n};
    return wr(field, fresh) && wr(field + 8, counts);
}

template <class Row> bool findRow(const Header& h, uint32_t key, Row& row, uint32_t& at) {
    uint32_t lo = 0, hi = h.count;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (!rd(h.ptr + mid * sizeof(Row), row)) return false;
        if (row.key < key) lo = mid + 1; else hi = mid;
    }
    at = lo;
    return lo < h.count && rd(h.ptr + lo * sizeof(Row), row) && row.key == key;
}
// Copy of a sorted game array with one row put in at `at`.
template <class Row> uintptr_t withRow(const Header& h, uint32_t at, const Row& row) {
    const uintptr_t p = gameAlloc((h.count + size_t{1}) * sizeof(Row));
    if (!p) return 0;
    uint8_t buf[4096];
    const size_t cut = at * sizeof(Row), total = h.count * sizeof(Row);
    for (size_t o = 0; o < total;) {
        size_t n = total - o < sizeof(buf) ? total - o : sizeof(buf);
        if (o < cut && o + n > cut) n = cut - o;
        if (!rdraw(h.ptr + o, buf, n) || !wrraw(p + o + (o >= cut ? sizeof(Row) : 0), buf, n)) return 0;
        o += n;
    }
    return wr(p + cut, row) ? p : 0;
}

// 1 ready, 0 later, -1 refused
int pickAmmo() {
    uint64_t r = 0;
    const uint64_t a[1] = {kCoil};
    if (!call(N_AMMO_OF, a, 1, &r, 1)) return 0;
    const uint32_t type = static_cast<uint32_t>(r);
    uint32_t mine[32]{}, ref[32]{};
    const uint64_t b[3] = {type, reinterpret_cast<uintptr_t>(mine), 0}, c[3] = {kTemplate, reinterpret_cast<uintptr_t>(ref), 0};
    if (!call(N_INFO, c, 3, &r, 1) || !(r & 0xff)) return 0;  // item database not there yet
    if (!type) { refuse("the Coil Shocker reports no ammo type"); return -1; }
    if (!call(N_INFO, b, 3, &r, 1) || !(r & 0xff) || mine[1] != ref[1] || mine[2] != ref[2]) {
        log(VISE_LOG_WARN, "ammo %08X category %08X group %08X, revolver ammo %08X %08X", type, mine[1], mine[2], ref[1], ref[2]);
        refuse("the Coil Shocker's ammo is not the same kind of item as revolver ammo");
        return -1;
    }
    ammo = type;
    log(VISE_LOG_INFO, "the Coil Shocker uses ammo %08X", ammo);
    return 1;
}

int addCosts() {
    uintptr_t db = 0;
    Header h{};
    if (!rd(base + kCostDb, db) || !db || !rd(db + 0x30, h) || !h.count) return 0;
    if (db == costDoneDb) return 1;
    Cost t{}, have{};
    uint32_t at = 0, tAt = 0;
    if (!findRow(h, kTemplate, t, tAt)) return 0;
    if (findRow(h, ammo, have, at)) { refuse("the ammo already has a price from somewhere else"); return -1; }
    Variant v[2]{};
    Currency cur{};
    if (t.variants.count != 2 || !rd(t.variants.ptr, v) || v[0].id != kCostFree || v[1].id != kCostShop ||
        v[0].pack != 50 || v[1].pack != 50 || v[0].currencies.count || v[1].currencies.count != 1 ||
        v[0].unlocks.count || v[1].unlocks.count || !rd(v[1].currencies.ptr, cur) || cur.id != kCash) {
        refuse("revolver ammo's price does not look as expected");
        return -1;
    }
    const uintptr_t pv = gameAlloc(sizeof(v)), pc = gameAlloc(sizeof(cur));
    if (!pv || !pc) { refuse("game allocator not available"); return -1; }
    cur.amount = price;
    v[0].pack = 1;  // the shop's gift is counted in these
    v[1].pack = pack;
    v[1].currencies.ptr = pc;
    v[1].currencies.count = v[1].currencies.cap = 1;
    Cost mine = t;
    mine.key = ammo;
    mine.a = mine.b = 0;
    mine.variants.ptr = pv;
    mine.variants.count = mine.variants.cap = 2;
    if (!wr(pc, cur) || !wr(pv, v)) return 0;
    const uintptr_t fresh = h.count < 0xFFFF ? withRow(h, at, mine) : 0;
    if (!fresh || !publish(base + kCostDb, db, db + 0x30, h, fresh, static_cast<uint16_t>(h.count + 1))) return 0;
    uint64_t n = 0;
    if (!ask(N_COSTS, ammo, n) || static_cast<uint32_t>(n) != 2) {
        publish(base + kCostDb, db, db + 0x30, Header{fresh, static_cast<uint16_t>(h.count + 1), static_cast<uint16_t>(h.count + 1), h.rest}, h.ptr, h.count);
        refuse("the game does not read the new price; taken back");
        return -1;
    }
    costDoneDb = db;
    log(VISE_LOG_INFO, "price set: pack of %u for $%u, a new Coil Shocker comes with %u", pack, price, pack * 3);
    return 1;
}

// Carry limit. A copy of the ammo's own limit list goes in place of the old one, so no other item can
// be affected. A surprise here only switches this part off; price and shop entry keep working.
void raiseLimit() {
    uintptr_t db = 0;
    Header items{}, h{};
    if (limitOff || maxAmmo <= kStockMax || !rd(base + kItemDb, db) || !db || db == limitDoneDb || !rd(db + 0x58, items) || !items.count) return;
    uint32_t lo = 0, hi = items.count, key = 0;
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (!rd(items.ptr + mid * uintptr_t{0x68}, key)) return;
        if (key < ammo) lo = mid + 1; else hi = mid;
    }
    const uintptr_t row = items.ptr + lo * uintptr_t{0x68}, def = row + 8;
    uint32_t id = 0;
    if (lo >= items.count || !rd(row, key) || key != ammo) return;  // not loaded yet
    SlotLimit list[8]{};
    int at = -1;
    if (!rd(def + 8, id) || id != ammo || !rd(def + 0x40, h) || !h.count || h.count > 8 || !rdraw(h.ptr, list, h.count * sizeof(SlotLimit))) {
        log(VISE_LOG_WARN, "%s", "carry limit left alone: the item record looks different");
        limitOff = true;
        return;
    }
    for (int i = 0; i < h.count; i++) if (list[i].slot == kAmmoSlot) at = i;
    if (at < 0 || list[at].max != kStockMax) {
        log(VISE_LOG_WARN, "carry limit left alone: expected %u, found %d", kStockMax, at < 0 ? -1 : static_cast<int>(list[at].max));
        limitOff = true;
        return;
    }
    list[at].max = maxAmmo;
    const uintptr_t fresh = gameAlloc(h.count * sizeof(SlotLimit));
    if (!fresh || !wrraw(fresh, list, h.count * sizeof(SlotLimit)) || !publish(base + kItemDb, db, def + 0x40, h, fresh, h.count)) return;
    const uint64_t a[3] = {ammo, kAmmoSlot, 0};
    uint64_t r = 0;
    if (!call(N_SLOT_MAX, a, 3, &r, 1) || static_cast<uint32_t>(r) != maxAmmo) {
        publish(base + kItemDb, db, def + 0x40, Header{fresh, h.count, h.count, h.rest}, h.ptr, h.count);
        log(VISE_LOG_WARN, "%s", "carry limit taken back: the game does not read the new value");
        limitOff = true;
        return;
    }
    limitDoneDb = db;
    log(VISE_LOG_INFO, "carry limit %u -> %u", kStockMax, maxAmmo);
}

bool unlockRecord(uint32_t key, uintptr_t& p) {
    uintptr_t db = 0;
    UnlockTable t{};
    if (!rd(base + kUnlockDb, db) || !db || !rd(db, t) || !t.slots || t.slots > 1048576 || (t.slots & (t.slots - 1)) || !t.rows) return false;
    uint32_t i = key & (t.slots - 1);
    for (int j = 0; j < 512; j++, i = (i + 1) & (t.slots - 1)) {
        UnlockRow r{};
        if (!rd(t.rows + i * sizeof(r), r) || !r.key) return false;
        if (r.key == key) { p = r.value; return p >= 0x10000; }
    }
    return false;
}
bool unlock() {
    if (yes(N_VISIBLE, ammo) && yes(N_UNLOCKED, ammo) && yes(N_FORSALE, ammo)) return true;
    uintptr_t p = 0;
    uint8_t f = 0;
    if (!unlockRecord(ammo, p) || !rd(p, f)) return false;
    const uint8_t next = f | kUnlockMask;
    if (next != f && !wr(p, next)) return false;
    return yes(N_VISIBLE, ammo) && yes(N_UNLOCKED, ammo) && yes(N_FORSALE, ammo);
}

uintptr_t findNode(uintptr_t node, int depth, int& budget, uint32_t want) {
    uint32_t key = 0;
    uintptr_t list = 0;
    uint16_t n = 0;
    if (depth > 8 || --budget < 0 || !rd(node, key)) return 0;
    if (key == want) return node;
    if (!rd(node + 0x18, list) || !rd(node + 0x20, n) || n > 128) return 0;
    for (uint16_t i = 0; i < n; i++) {
        uintptr_t c = 0;
        if (!rd(list + i * sizeof(c), c)) return 0;
        if (const uintptr_t f = findNode(c, depth + 1, budget, want)) return f;
    }
    return 0;
}

// Root nodes of the gun shop's menu; 0 when not loaded or not there.
uintptr_t gunShopNode(uint32_t key, const Header& menus) {
    for (uint32_t i = 0; i < menus.count; i++) {
        uint32_t k = 0;
        Header roots{};
        if (!rd(menus.ptr + i * 0x28, k) || k != kGunSet) continue;
        if (!rd(menus.ptr + i * 0x28 + 8, roots) || roots.count > 128) return 0;
        int budget = 400;
        for (uint32_t j = 0; j < roots.count; j++) {
            uintptr_t c = 0;
            if (rd(roots.ptr + j * sizeof(c), c)) if (const uintptr_t n = findNode(c, 0, budget, key)) return n;
        }
    }
    return 0;
}

// One field of the row the weapon plugin added. Anything unexpected: leave it, the rest keeps working.
void closeCustomPage() {
    uintptr_t db = 0;
    Header menus{}, list{};
    if (!rd(base + kMenuDb, db) || !db || db == pageDoneDb || db != menuDoneDb || !rd(db + 0x10, menus) || menus.count > 4096) return;
    pageDoneDb = db;
    const uintptr_t node = gunShopNode(kPistolNode, menus);
    if (node && rd(node + 0x28, list) && list.count && list.count <= 64)
        for (uint32_t i = 0; i < list.count; i++) {
            const uintptr_t at = list.ptr + i * sizeof(MenuRow);
            MenuRow r{};
            if (!rd(at, r) || r.key != kCoil) continue;
            uintptr_t now = 0;
            if (r.tag != kItemTag || r.group != kPistolPage || !rd(base + kMenuDb, now) || now != db) break;
            if (!wr(at + offsetof(MenuRow, group), uint32_t{0})) break;
            log(VISE_LOG_INFO, "%s", "the Coil Shocker's empty customization page is closed");
            return;
        }
    log(VISE_LOG_WARN, "%s", "customization page left alone: the shop's row looks different");
}

int addToShop() {
    uintptr_t db = 0;
    Header sets{}, menus{};
    if (!rd(base + kMenuDb, db) || !db) return 0;
    if (db == menuDoneDb) return 1;
    if (!rd(db + 0x20, sets) || !rd(db + 0x10, menus) || !sets.count || sets.count > 4096 || menus.count > 4096) return 0;
    // Source list, sorted by item.
    uintptr_t srcField = 0;
    Header src{};
    for (uint32_t i = 0; i < sets.count && !srcField; i++) {
        uint32_t k = 0;
        if (!rd(sets.ptr + i * 0x18, k)) return 0;
        if (k == kGunSet) srcField = sets.ptr + i * 0x18 + 8;
    }
    if (!srcField || !rd(srcField, src) || !src.count || src.count > 1000) return 0;
    SourceRow row{};
    uint32_t at = 0;
    // The weapon plugin expects the untouched list, so it goes first.
    if (!findRow(src, kCoil, row, at)) return 0;
    if (!findRow(src, kTemplate, row, at) || row.node != kAmmoNode) { refuse("revolver ammo is not where it should be in the shop"); return -1; }
    // Menu node.
    const uintptr_t node = gunShopNode(kAmmoNode, menus);
    Header list{};
    MenuRow rows[33]{};
    if (!node || !rd(node + 0x28, list) || !list.count || list.count > 32 || !rdraw(list.ptr, rows, list.count * sizeof(MenuRow))) {
        refuse("the shop's ammo page was not found");
        return -1;
    }
    int ref = -1, mine = -1;
    for (int i = 0; i < list.count; i++) {
        if (rows[i].key == kTemplate && rows[i].tag == kItemTag) ref = i;
        if (rows[i].key == ammo) mine = i;
    }
    if (ref < 0) { refuse("the shop's ammo page looks different"); return -1; }
    if (!findRow(src, ammo, row, at)) {
        const uintptr_t fresh = withRow(src, at, SourceRow{ammo, kAmmoNode});
        if (!fresh || !publish(base + kMenuDb, db, srcField, src, fresh, static_cast<uint16_t>(src.count + 1))) return 0;
    }
    if (mine < 0) {
        rows[list.count] = rows[ref];
        rows[list.count].key = ammo;
        const uintptr_t fresh = gameAlloc((list.count + size_t{1}) * sizeof(MenuRow));
        if (!fresh || !wrraw(fresh, rows, (list.count + size_t{1}) * sizeof(MenuRow)) ||
            !publish(base + kMenuDb, db, node + 0x28, list, fresh, static_cast<uint16_t>(list.count + 1))) return 0;
    }
    const uint64_t a[5] = {ammo, kGunSet, 0, kAmmoNode, 0};
    uint64_t r = 0;
    const bool listed = call(N_LISTED, a, 5, &r, 1) && (r & 0xff);
    menuDoneDb = db;
    log(listed ? VISE_LOG_INFO : VISE_LOG_WARN, "gun shop ammo page: %u -> %u entries, listed=%d", list.count, mine < 0 ? list.count + 1u : list.count, listed ? 1 : 0);
    return 1;
}

void nameIt() {
    textDone = true;
    uint64_t r = 0;
    const uint64_t a[1] = {ammo};
    if (call(N_LABEL, a, 1, &r, 1) && (r & 0xff)) return;  // the game has a name of its own
    const uint64_t b[2] = {ammo, reinterpret_cast<uintptr_t>(label)};
    const bool ok = call(N_TEXT_SET, b, 2, &r, 1) && static_cast<int32_t>(r) == 1;
    log(ok ? VISE_LOG_INFO : VISE_LOG_WARN, "no name in the game, set own name: %d", ok ? 1 : 0);
}

// Only reports to the log.
void watchPlayer() {
    uint64_t ped[2]{}, r = 0;
    if (!call(N_PED, nullptr, 0, ped, 2) || (!ped[0] && !ped[1])) { owned = -1; return; }
    if (ped[0] != lastPed[0] || ped[1] != lastPed[1]) {
        lastPed[0] = ped[0]; lastPed[1] = ped[1];
        owned = lastAmmo = -1;
    }
    const uint64_t h[5] = {ped[0], ped[1], kCoil, 0, 0}, m[3] = {ped[0], ped[1], ammo};
    if (!call(N_HAS, h, 5, &r, 1)) return;
    const int now = (r & 0xff) ? 1 : 0;
    if (!call(N_AMMO, m, 3, &r, 1)) return;
    const int count = static_cast<int32_t>(r);
    if (now == 1 && owned != 1) {
        int32_t most = -1;
        const uint64_t q[4] = {ped[0], ped[1], reinterpret_cast<uintptr_t>(&most), ammo}, c[3] = {ped[0], ped[1], kCoil};
        uint64_t clip = 0;
        if (!call(N_MAX_AMMO, q, 4, &r, 1) || !(r & 0xff)) most = -1;
        const bool clipOk = call(N_CLIP, c, 3, &clip, 1);
        log(VISE_LOG_INFO, "player has the Coil Shocker: ammo %d, most %d, magazine %d", count, most, clipOk ? static_cast<int32_t>(clip) : -1);
    }
    owned = now;
    if (now && count > lastAmmo && lastAmmo >= 0) log(VISE_LOG_INFO, "Coil Shocker ammo %d -> %d", lastAmmo, count);
    lastAmmo = count;
}

void VISE_CALL tick(void*, double dt) {
    wait -= dt;
    if (stopped || wait > 0) return;
    wait = 0.5;
    if (!base) {
        vise_target_image_info_v1 img{};
        img.size = sizeof(img);
        if (api->target_image(api->ctx, &img) != VISE_OK || !img.base_address) return;
        if (img.image_size != kImageSize || img.coff_timestamp != kImageStamp) return refuse("other game build");
        base = static_cast<uintptr_t>(img.base_address);
    }
    if (!ammo && pickAmmo() != 1) return;
    raiseLimit();
    if (addCosts() != 1) return;
    if (!textDone) nameIt();
    if (!unlock()) {
        if (!waitLogged) { log(VISE_LOG_WARN, "%s", "ammo not unlocked yet, trying again"); waitLogged = true; }
    } else if (addToShop() < 0) return;
    closeCustomPage();
    watchPlayer();
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!host || !info || host->abi_major != 1 || host->abi_minor < 2 ||
        host->size < offsetof(vise_host_api_v1, target_image) + sizeof(host->target_image) ||
        !host->target_image || !host->invoke_native || !host->register_tick)
        return VISE_ERR_ABI_MISMATCH;
    api = host;
    info->size = sizeof(*info);
    info->abi_major = 1;
    info->abi_minor = 2;
    info->name = sv("Coil Shocker Ammo");
    info->version = sv("0.3.2");
    info->author = sv("Local mod");
#ifdef _WIN32
    HMODULE self = nullptr;
    char path[MAX_PATH]{};
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(&tick), &self) &&
        GetModuleFileNameA(self, path, MAX_PATH - 1)) {
        if (char* dot = std::strrchr(path, '.')) {
            if (dot + 5 < path + MAX_PATH) {
                std::memcpy(dot, ".ini", 5);
                const UINT k = GetPrivateProfileIntA("ammo", "pack", 4, path), c = GetPrivateProfileIntA("ammo", "price", 20, path),
                    m = GetPrivateProfileIntA("ammo", "max", 36, path);
                if (k >= 1 && k <= 12) pack = k;
                if (c >= 1 && c <= 100000) price = c;
                if (m >= kStockMax && m <= 999) maxAmmo = m;
                char name[sizeof(label)]{};
                if (GetPrivateProfileStringA("ammo", "name", "", name, sizeof(name), path)) std::memcpy(label, name, sizeof(label));
            }
        }
    }
#endif
    log(VISE_LOG_INFO, "loaded v0.3.2, pack %u for $%u, carry limit %u", pack, price, maxAmmo);
    return host->register_tick(host->ctx, tick, nullptr, &tickHandle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    stopped = true;
    if (tickHandle.id && host->unregister_tick) host->unregister_tick(host->ctx, tickHandle);
}
