// Mobile Tour (owner, 2026-11-09; analysis/mobile_tour.md): mobile's own World Tour - its 7 pamphlets and 80 events -
// as a second tour, opened from the main menu's INVITE FRIENDS slot relabelled MOBILE TOUR once every World Tour event
// and Grand Prix has at least one star. No rewards but the next pamphlet; every event on Expert (the difficulty screen
// is skipped).
//
// The game has room for one tour (10 chapters, 250 events, a 100-row menu), so both are built at start-up and swapped:
// GameDatabase::SetupWorldTourData runs twice, the second time reading the mobile tour's tables (WTEventsMobile /
// WTChapterInfoMobile, tools/saartplus_build.py mobile_tour) through ExcelData::GetWorksheet, and each set's chapter and
// event pointers are kept. The game's arrays hold the console tour except while the Mobile Tour is open. Saves match
// progress by row hash: while the profile is saved or loaded the event array holds both tours (58 + 80 of 250 slots)
// and the chapter array the console's (10 slots); the mobile pamphlets' Unlocked flags are worked out from their events.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "host_config.h"
#include "imports.h"
#include "imports_internal.h"
#include "lifted_rt.h"

extern "C" {
void fn_0042e5f4_orig(CPUState* c);
extern void (*override_fn_0042e5f4)(CPUState* c);
void fn_004e3e84_orig(CPUState* c);
extern void (*override_fn_004e3e84)(CPUState* c);
void fn_00473b78_orig(CPUState* c);
extern void (*override_fn_00473b78)(CPUState* c);
void fn_00480578_orig(CPUState* c);
extern void (*override_fn_00480578)(CPUState* c);
void fn_004c34d0_orig(CPUState* c);
extern void (*override_fn_004c34d0)(CPUState* c);
}

namespace guest {
namespace {

constexpr uint32_t kEvents = 0x00a5c52c, kNumEvents = 0x00a5caa8;      // GameDatabase: 250 EventInfo*
constexpr uint32_t kChapters = 0x00a5c914, kNumChapters = 0x00a5caac;  // 10 Chapter*
constexpr uint32_t kNumGPs = 0x00a5cab0, kGPs = 0x00a5c93c;
constexpr uint32_t kFrontEnd = 0x009c3ce4;  // cFrontEndManager singleton (+0xb0 / +0xb4 current chapter / event, +0x124 mode)
constexpr uint32_t kProfile = 0x00a46fec;   // g_ASNProfile (+0x65c difficulty: 3 Expert)
constexpr uint32_t kGetWorksheetByHash = 0x0042e5b8;  // ExcelData::GetWorksheet(unsigned int)
constexpr uint32_t kNextState = 0x004908b4;           // cFrontEndScene::NextState()
constexpr uint32_t kMaxEvents = 250, kMaxChapters = 10;

struct Set {
    std::vector<uint32_t> events, chapters;
};
Set g_console, g_mobile;
bool g_mobile_ready = false, g_mobile_open = false, g_loading_mobile = false;
uint32_t g_console_cur[2] = {0xffffffffu, 0xffffffffu}, g_mobile_cur[2] = {0xffffffffu, 0xffffffffu};

Set read_arrays() {
    Set s;
    for (uint32_t i = 0, n = ld32(kNumEvents); i < n && i < kMaxEvents; ++i) s.events.push_back(ld32(kEvents + 4 * i));
    for (uint32_t i = 0, n = ld32(kNumChapters); i < n && i < kMaxChapters; ++i) s.chapters.push_back(ld32(kChapters + 4 * i));
    return s;
}
void write_arrays(const std::vector<uint32_t>& events, const std::vector<uint32_t>& chapters) {
    for (uint32_t i = 0; i < kMaxEvents; ++i) st32(kEvents + 4 * i, i < events.size() ? events[i] : 0);
    st32(kNumEvents, (uint32_t)events.size());
    for (uint32_t i = 0; i < kMaxChapters; ++i) st32(kChapters + 4 * i, i < chapters.size() ? chapters[i] : 0);
    st32(kNumChapters, (uint32_t)chapters.size());
}
const Set& active() { return g_mobile_open ? g_mobile : g_console; }

std::string guest_cstr(uint32_t p, size_t max = 64) {
    std::string s;
    for (size_t k = 0; p && k < max; ++k) {
        const char ch = (char)ld8(p + (uint32_t)k);
        if (!ch) break;
        s += ch;
    }
    return s;
}

// ExcelData::GetWorksheet(const char*): while the mobile tour is being set up, its own tables
void get_worksheet(CPUState* c) {
    if (g_loading_mobile) {
        const std::string name = guest_cstr(c->r[1]);
        if (name == "WTEvents" || name == "WTChapterInfo") {
            c->r[0] = guest_invoke(c, kGetWorksheetByHash, {c->r[0], sumohash((name == "WTEvents" ? "WTEventsMobile" : "WTChapterInfoMobile"))});
            c->r[15] = c->r[14];
            return;
        }
    }
    fn_0042e5f4_orig(c);
}

// GameDatabase::SetupWorldTourData: the console tour, then the mobile one (if the add-on has it), then the console's arrays back
void setup_world_tour(CPUState* c) {
    const uint32_t lr = c->r[14];
    fn_004e3e84_orig(c);
    g_console = read_arrays();
    g_mobile_ready = false;
    g_mobile_open = false;

    // The mobile tables exist only in the optional SAART+ add-on. Do not call
    // SetupWorldTourData a second time against the plain Android OBB: the game
    // assumes its requested worksheet exists and can dereference a null result.
    const std::string& addon = host_config().addon_file;
    FILE* addon_file = addon.empty() ? nullptr : std::fopen(addon.c_str(), "rb");
    if (!addon_file) {
        g_mobile = Set{};
        write_arrays(g_console.events, g_console.chapters);
        host_log("[mobiletour] no SAART+ add-on; mobile tour skipped\\n");
        c->r[15] = lr;
        return;
    }
    std::fclose(addon_file);

    g_loading_mobile = true;
    c->r[14] = lr;
    fn_004e3e84_orig(c);
    g_loading_mobile = false;
    g_mobile = read_arrays();
    g_mobile_ready = !g_mobile.chapters.empty() && !g_mobile.events.empty() && g_mobile.events.size() != g_console.events.size();
    write_arrays(g_console.events, g_console.chapters);
    char b[160];
    std::snprintf(b, sizeof b, "[mobiletour] console tour %zu chapters %zu events; mobile tour %zu chapters %zu events%s\n", g_console.chapters.size(),
                  g_console.events.size(), g_mobile.chapters.size(), g_mobile.events.size(), g_mobile_ready ? "" : " - NOT available");
    host_log(b);
    if (!g_mobile_ready) g_mobile = Set{};
    c->r[15] = lr;
}

// both tours' events (by hash in the save) and the console's chapters while the profile is read or written
void both_tours() {
    std::vector<uint32_t> ev = g_console.events;
    for (uint32_t e : g_mobile.events)
        if (ev.size() < kMaxEvents) ev.push_back(e);
    write_arrays(ev, g_console.chapters);
}
void restore_active() { write_arrays(active().events, active().chapters); }

// Chapter: +9 Unlocked, +0xa Played, +0x58 events, +0xe8 count. EventInfo: +0x108 completed difficulty, +0x11c unlocked.
// A mobile pamphlet is open when the last event of the one before is done (the game unlocks it then); its first event too.
void mobile_chapter_states() {
    for (size_t k = 0; k < g_mobile.chapters.size(); ++k) {
        const uint32_t ch = g_mobile.chapters[k];
        bool open = k == 0;
        if (k > 0) {
            const uint32_t prev = g_mobile.chapters[k - 1], n = ld32(prev + 0xe8);
            const uint32_t last = n ? ld32(prev + 0x58 + 4 * (n - 1)) : 0;
            open = last && ld32(last + 0x108) > 0;
        }
        if (open) {
            st8(ch + 9, 1);
            st8(ch + 0xa, 1);
            const uint32_t first = ld32(ch + 0xe8) ? ld32(ch + 0x58) : 0;
            if (first) st8(first + 0x11c, 1);
        }
    }
}

void unlock_mirror_cups();
void unlock_cup_characters(CPUState* c, const char* where = "save loaded");
// Ryo's purchase and upgrades (dragon's EconomyInfo +9 purchased / +0xc Locked, and his 20 dragon_Upgrade_* items),
// which the save does not keep: cASNProfile::OnSave2 leaves dragon out (ELF 0x4710c8: mobile's Ryo was a weekly-challenge
// loan, never kept), and his upgrades came back reset too (owner, 2026-11-26: "his upgrades also keep resetting").
// Kept in our own file next to the save: written with each save and as soon as one of them changes on the character
// select (the game had not saved after the purchase: the next launch asked again), applied after each load. Only ever
// gives (purchased 1, Locked 0), never takes away. (overrides.cpp economy_info_by_hash has the whole story.)
constexpr uint32_t kRyoEconomy = 0x00492c2c;  // FeGameDatabaseHelpers::GetCharactersEconomyInfo(unsigned)
constexpr uint32_t kItemEconomy = 0x004bfff4; // FeGameDatabaseHelpers::GetEconomyInfoByHash(unsigned)
constexpr uint32_t kRyoHash = 0x19a04d1f;     // sumohash("dragon")
constexpr const char* kRyoUpgrades[] = {"Acceleration1", "Acceleration2", "Acceleration3", "Speed1", "Speed2", "Speed3",
                                        "Handling1", "Handling2", "Handling3", "Attack1", "Attack2", "Attack3",
                                        "Defense1", "Defense2", "Defense3", "Elite_RiskBoost", "Elite_BoostTime",
                                        "Elite_GridShuffle", "Elite_DriftBoost", "Elite_Tumbler"};
constexpr int kRyoItems = 1 + (int)(sizeof kRyoUpgrades / sizeof kRyoUpgrades[0]);
std::string ryo_file() { return host_config().run_dir + "/saartplus_ryo.txt"; }
uint32_t g_ryo_hash[kRyoItems] = {}, g_ryo_eco[kRyoItems] = {};
uint32_t ryo_entry(CPUState* c, int k) {  // looked up once, again if the entry no longer carries its hash
    if (!g_ryo_hash[0]) {
        g_ryo_hash[0] = kRyoHash;
        for (int i = 1; i < kRyoItems; ++i) g_ryo_hash[i] = sumohash((std::string("dragon_Upgrade_") + kRyoUpgrades[i - 1]).c_str());
    }
    uint32_t& e = g_ryo_eco[k];
    if (!e || ld32(e + 4) != g_ryo_hash[k]) e = guest_invoke(c, k ? kItemEconomy : kRyoEconomy, {g_ryo_hash[k]});
    return e;
}
bool g_ryo_loaded = false;  // (the game saves once at start-up, before its first load: that save must not overwrite the
                            // file with the defaults - owner, 2026-11-26: "restarting the game locks him again")
void ryo_save(CPUState* c) {
    if (!g_ryo_loaded) return;
    std::string out;
    int bought = 0, ups = 0;
    for (int k = 0; k < kRyoItems; ++k) {
        const uint32_t e = ryo_entry(c, k);
        if (!e) continue;
        char line[48];
        std::snprintf(line, sizeof line, "%08x %u %u\n", g_ryo_hash[k], ld8(e + 9), ld8(e + 0xc));
        out += line;
        if (k == 0) bought = ld8(e + 9);
        else ups += ld8(e + 9) ? 1 : 0;
    }
    if (out.empty()) return;
    if (FILE* f = std::fopen(ryo_file().c_str(), "w")) {
        std::fputs(out.c_str(), f);
        std::fclose(f);
        static std::string last;
        const std::string now = std::to_string(bought) + "/" + std::to_string(ups);
        if (now != last) host_log("[ryo] saved: purchased " + std::to_string(bought) + ", upgrades bought " + std::to_string(ups) + "\n");
        last = now;
    }
}
// (each frame on the character select: written as soon as a flag changes)
void ryo_watch(CPUState* c) {
    static uint64_t last = ~0ull;
    uint64_t sig = 0;
    for (int k = 0; k < kRyoItems; ++k) {
        const uint32_t e = ryo_entry(c, k);
        sig = sig * 4 + (e ? (uint64_t)(ld8(e + 9) ? 1 : 0) * 2 + (ld8(e + 0xc) ? 1 : 0) : 3);
    }
    if (sig == last) return;
    const bool first = last == ~0ull;
    last = sig;
    if (!first) ryo_save(c);  // (the state on entering: what the load already has)
}
void ryo_load(CPUState* c) {
    g_ryo_loaded = true;
    int bought = 0, ups = 0, lines = 0;
    FILE* f = std::fopen(ryo_file().c_str(), "r");
    if (f) {
        char buf[64];
        while (std::fgets(buf, sizeof buf, f)) {
            unsigned h = 0, b = 0, l = 1;
            int old = 0;
            if (std::sscanf(buf, "purchased %d", &old) == 1) {  // (the first file's form: Ryo alone)
                h = kRyoHash, b = (unsigned)old, l = 1;
            } else if (std::sscanf(buf, "%x %u %u", &h, &b, &l) != 3) {
                continue;
            }
            ++lines;
            for (int k = 0; k < kRyoItems; ++k) {
                if (ryo_entry(c, k) == 0 || g_ryo_hash[k] != h) continue;
                const uint32_t e = g_ryo_eco[k];
                if (b) st8(e + 9, 1), (k ? ++ups : bought = 1);
                if (!l) st8(e + 0xc, 0);
            }
        }
        std::fclose(f);
    }
    host_log(std::string("[ryo] loaded: ") + (f ? "purchased " + std::to_string(bought) + ", upgrades bought " + std::to_string(ups) + " (" + std::to_string(lines) + " lines)" : std::string("no file yet")) + "\n");
}
// One-time ring count (owner, 2026-11-26: "set my current rings to 30000"): a file run_dir/saartplus_set_rings.txt with
// the number, applied after the next load through the game's own cASNProfile::OtherProgress::AddRings (guest 0x4d06a8;
// OtherProgress = profile + 0x654, its ring count at +0x1c, kept doubled), then deleted.
constexpr uint32_t kAddRings = 0x004d06a8;
void set_rings_request(CPUState* c) {
    const std::string path = host_config().run_dir + "/saartplus_set_rings.txt";
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return;
    long want = -1;
    if (std::fscanf(f, "%ld", &want) != 1) want = -1;
    std::fclose(f);
    std::remove(path.c_str());
    const uint32_t prof = ld32(kProfile);
    if (!prof || want < 0 || want > 10000000) {
        host_log("[rings] set-rings request ignored (no profile or a bad number)\n");
        return;
    }
    const uint32_t other = prof + 0x654;
    const int32_t before = (int32_t)ld32(other + 0x1c) / 2;
    guest_invoke(c, kAddRings, {other, (uint32_t)(int32_t)(want - before)});
    host_log("[rings] set to " + std::to_string(want) + " (was " + std::to_string(before) + "; stored now " + std::to_string((int32_t)ld32(other + 0x1c)) + ")\n");
}
void profile_load(CPUState* c) {
    const uint32_t lr = c->r[14];
    if (g_mobile_ready) both_tours();
    fn_00473b78_orig(c);
    unlock_mirror_cups();
    unlock_cup_characters(c);
    ryo_load(c);
    set_rings_request(c);
    if (g_mobile_ready) {
        const uint32_t mgr = ld32(kFrontEnd);
        if (g_mobile_open) {  // (a reload while the Mobile Tour is open: keep it open)
            g_console_cur[0] = ld32(mgr + 0xb0), g_console_cur[1] = ld32(mgr + 0xb4);
        }
        restore_active();
        mobile_chapter_states();
    }
    c->r[15] = lr;
}

void profile_save(CPUState* c) {
    const uint32_t lr = c->r[14];
    uint32_t cur[2] = {0, 0};
    const uint32_t mgr = ld32(kFrontEnd);
    if (g_mobile_ready) {
        both_tours();
        if (g_mobile_open) {  // the saved current event is the console tour's (an index into its events)
            cur[0] = ld32(mgr + 0xb0), cur[1] = ld32(mgr + 0xb4);
            st32(mgr + 0xb0, g_console_cur[0]), st32(mgr + 0xb4, g_console_cur[1]);
            // (with both tours in the array the console's chapters are first: its indexes stay valid)
        }
    }
    fn_00480578_orig(c);
    ryo_save(c);
    if (g_mobile_ready) {
        if (g_mobile_open) st32(mgr + 0xb0, cur[0]), st32(mgr + 0xb4, cur[1]);
        restore_active();
    }
    c->r[15] = lr;
}

constexpr uint32_t kNormalGPs = 5;  // GP_1..5; GP_6..10 are their mirror cups (tools/saartplus_build.py gp_mirror_cups)
// The CONSOLE CUP (5) opens the first mirror cup, each mirror cup the next (owner; the unlock in the previous cup's
// GPInfo). A Console Cup finished before the mirror cups existed gave its unlocks long ago, so on every load: cup k
// (5..9) with GPInfo +0x10 > 0 -> cup k + 1's +8 (unlocked) set
void unlock_mirror_cups() {
    const uint32_t n = ld32(kNumGPs);
    if (n < 2 * kNormalGPs) return;
    int opened = 0;
    for (uint32_t i = kNormalGPs - 1; i + 1 < 2 * kNormalGPs; ++i) {
        const uint32_t gp = ld32(kGPs + 4 * i), next = ld32(kGPs + 4 * (i + 1));
        if (gp && next && ld32(gp + 0x10) > 0 && !ld8(next + 8)) st8(next + 8, 1), ++opened;
    }
    if (opened) host_log("[gp] " + std::to_string(opened) + " mirror cups unlocked (their cups already finished)\n");
}

// Characters a console cup unlocks that the game did not keep (owner, 2026-11-26: "i unlocked ryo but hes still black and i
// cant buy him" after the ARCADE CUP; the next sessions' opponents log still had dragon locked). The cup's unlock runs
// cFrontEndManager::HandleUnlockCharacter (guest 0x492c8c): its economy entry by hash (0x492c2c), the popup if Locked and +8,
// then Locked (+0xc) = 0 - in memory; the save did not bring it back. As unlock_mirror_cups: on every load, a cup with
// GPInfo +0x10 > 0 (finished) clears Locked of the characters it unlocks (tools/saartplus_build.py GP_CHARACTER_UNLOCKS),
// through the same lookup. Logs each such character's state.
constexpr uint32_t kEconomyByHash = 0x00492c2c;  // FeGameDatabaseHelpers::GetCharactersEconomyInfo(unsigned) (CSV 0x482c2c + 0x10000)
struct CupCharacter {
    uint32_t cup;  // 1-based GP number
    const char* name;
};
constexpr CupCharacter kCupCharacters[] = {{4, "dragon"},     // Ryo: the ARCADE CUP
                                          {0, "segabot"}};   // AGES: no cup (owner, 2026-12-25: stars alone buy him; saves made before keep him Locked)
uint32_t g_cup_char_eco = 0;  // dragon's economy entry as the load found it (checker: the same one later?)
void unlock_cup_characters(CPUState* c, const char* where) {
    const uint32_t n = ld32(kNumGPs);
    for (const CupCharacter& u : kCupCharacters) {
        const uint32_t gp = u.cup && u.cup <= n ? ld32(kGPs + 4 * (u.cup - 1)) : 0;
        const uint32_t best = u.cup == 0 ? 1 : gp ? ld32(gp + 0x10) : 0;  // (cup 0: no condition)
        const uint32_t eco = guest_invoke(c, kEconomyByHash, {sumohash(u.name)});
        const int locked = eco ? ld8(eco + 0xc) : -1;
        if (best > 0 && locked == 1) st8(eco + 0xc, 0);
        static int logged = 0;
        char ptr[64];
        std::snprintf(ptr, sizeof ptr, " (entry %08x%s)", eco, u.cup && g_cup_char_eco && eco != g_cup_char_eco ? ", not the one the load found" : "");
        if (u.cup && std::strcmp(where, "save loaded") == 0) g_cup_char_eco = eco;
        if (logged++ < 16)
            host_log(std::string("[gp] ") + where + ": cup " + std::to_string(u.cup) + " (" + (gp ? std::to_string(best) : std::string("no cup")) + " = best podium difficulty + 1) unlocks " +
                     u.name + ": economy " + (eco ? (locked ? "locked" : "unlocked") : std::string("not found")) + ptr +
                     (best > 0 && locked == 1 ? " -> unlocked now (cup already finished)" : "") + "\n");
    }
}

// at least one star on every console World Tour event and every Grand Prix (GPInfo +0x10: best podium difficulty + 1)
constexpr bool kTestUnlocked = false;  // true: open from the start (testing). Off again 2026-12-28 (owner: a new install had it open); on 2026-11-17 .. 12-28 for the water tests
bool mobile_tour_unlocked() {
    if (!g_mobile_ready || g_console.events.empty()) return false;
    if (kTestUnlocked) return true;
    for (uint32_t e : g_console.events)
        if (!e || ld32(e + 0x108) == 0) return false;
    const uint32_t n = std::min<uint32_t>(ld32(kNumGPs), kNormalGPs);  // (the mirror cups 6..10 do not count)
    if (!n) return false;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t gp = ld32(kGPs + 4 * i);
        if (!gp || ld32(gp + 0x10) == 0) return false;
    }
    return true;
}

void open_mobile() {
    if (g_mobile_open || !g_mobile_ready) return;
    const uint32_t mgr = ld32(kFrontEnd);
    g_console_cur[0] = ld32(mgr + 0xb0), g_console_cur[1] = ld32(mgr + 0xb4);
    g_mobile_open = true;
    restore_active();
    mobile_chapter_states();
    st32(mgr + 0xb0, g_mobile_cur[0]), st32(mgr + 0xb4, g_mobile_cur[1]);
    st32(mgr + 0x124, 2);  // World Tour mode
    host_log("[mobiletour] opened\n");
}
void close_mobile() {
    if (!g_mobile_open) return;
    const uint32_t mgr = ld32(kFrontEnd);
    g_mobile_cur[0] = ld32(mgr + 0xb0), g_mobile_cur[1] = ld32(mgr + 0xb4);
    g_mobile_open = false;
    restore_active();
    st32(mgr + 0xb0, g_console_cur[0]), st32(mgr + 0xb4, g_console_cur[1]);
    host_log("[mobiletour] closed\n");
}

bool g_skipped_forward = false;
// ciOSEventSelectWorldTour::Finish, an event picked (+0x45f0 0, +0x45f8 -1): it makes the difficulty screen, whose
// own default then lands in g_ASNProfile +0x65c (owner, 2026-11-09: Easy; and the screen showed for a moment). In the
// Mobile Tour it does what the difficulty screen's GO does instead (ciOSDifficultySelect::Finish 0x4c2fa8): World Tour
// mode, Expert, a new ciOSCharacterSelect added.
constexpr uint32_t kOperatorNew = 0x0034fbc0, kCharSelectCtor = 0x004b0d14, kAddScene = 0x004a8d84;
constexpr uint32_t kCharSelectName = 0x00847f7b;  // "ciOSCharacterSelect"
constexpr uint32_t kDifficultyPreselect = 0x00a56798, kCharSelectFlag = 0x00a567b9;
void event_select_finish(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    if (!g_mobile_open || ld32(self + 0x45f0) != 0 || ld32(self + 0x45f8) != 0xffffffffu) return fn_004c34d0_orig(c);
    const uint32_t mgr = ld32(kFrontEnd);
    st32(mgr + 0x124, 2);
    st32(kDifficultyPreselect, 0);
    st8(kCharSelectFlag, 0);
    st32(ld32(kProfile) + 0x65c, 3);
    const uint32_t scene = guest_invoke(c, kOperatorNew, {0xb60});
    guest_invoke(c, kCharSelectCtor, {scene});
    guest_invoke(c, kAddScene, {mgr, kCharSelectName, scene, 3});
    g_skipped_forward = true;  // a difficulty screen now is the way back (mobile_tour_difficulty)
    host_log("[mobiletour] event picked: Expert, straight to the character select\n");
    c->r[15] = lr;
}
bool g_opening = false;     // tapped: the main menu still runs its way out (it must not close the tour again)
uint32_t g_handled_difficulty = 0;  // the difficulty screen already sent on (reset when another screen runs: addresses get reused)

}  // namespace

bool mobile_tour_is_unlocked() { return mobile_tour_unlocked(); }
bool mobile_tour_open() { return g_mobile_open; }

// main menu: any frame of it closes the Mobile Tour (back to the console tour)
void mobile_tour_main_menu() {
    if (g_opening) return;
    close_mobile();
    g_skipped_forward = false;
    g_handled_difficulty = 0;
}

// the MOBILE TOUR tap (the Daily Challenge bubble, area 0x70): the Mobile Tour opened before the game's own press
// handling runs (sound, bubble animation, NextState); the caller then sends the menu on as its entry 3 (the pamphlets)
bool mobile_tour_tap() {
    if (!mobile_tour_unlocked()) {
        host_log("[mobiletour] tapped while locked\n");
        return false;
    }
    open_mobile();
    g_opening = true;
    return true;
}

// ciOSDifficultySelect, each update while the Mobile Tour is open: on the way in, Expert and on to the character select
// (the screen's GO path: +0x24 0, +0x28 -1); coming back from the character select, on back to the pamphlets (+0x24 1)
void mobile_tour_difficulty(CPUState* c, uint32_t screen) {
    if (!g_mobile_open) return;
    if (g_handled_difficulty == screen) return;
    g_handled_difficulty = screen;
    if (!g_skipped_forward) {
        st32(ld32(kProfile) + 0x65c, 3);
        st32(screen + 0x24, 0);
        st32(screen + 0x28, 0xffffffffu);
        g_skipped_forward = true;
        host_log("[mobiletour] difficulty: Expert, on to the character select\n");
    } else {
        st32(screen + 0x24, 1);
        g_skipped_forward = false;
        host_log("[mobiletour] difficulty: back to the pamphlets\n");
    }
    guest_invoke(c, kNextState, {screen});
}
// the pamphlets screen: a later difficulty screen is a way in again
void mobile_tour_event_select() {
    g_opening = false;
    g_skipped_forward = false;
    g_handled_difficulty = 0;
}
// the character select: a later difficulty screen is the way back
void mobile_tour_character_select_ryo(CPUState* c) { ryo_watch(c); }

void mobile_tour_character_select() {
    g_handled_difficulty = 0;
    if (g_mobile_open) st32(ld32(kProfile) + 0x65c, 3);  // Expert, whatever else wrote it
}

void mobile_tour_install() {
    override_fn_0042e5f4 = get_worksheet;
    override_fn_004e3e84 = setup_world_tour;
    override_fn_00473b78 = profile_load;
    override_fn_00480578 = profile_save;
    override_fn_004c34d0 = event_select_finish;
}

}  // namespace guest
