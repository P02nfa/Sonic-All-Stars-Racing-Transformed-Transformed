// Host replacements for specific lifted functions (listed in tools/lift_overrides.txt). Each one calls the
// original lifted body (fn_<addr>_orig) and adjusts state around it; nothing is installed unless the
// HostConfig asks for it, so the default is the exact original behaviour.
//
// MakeHWDecisions(SlRendererInitParams*)  vaddr 0x33af20, called from SlRenderer_Platform::EvaluateExtensions
//   through params->callback, after the GPU profile has been chosen from the GL_RENDERER string and before
//   the anisotropy cap params[0] is applied. On a phone it picks: render scale by GPU profile
//   (0 -> 0.5, 1 -> 0.667, 2 -> 0.75, 3 -> 0.88, 4 -> 1.0) capped at 1280 pixels of width; anisotropy cap 1.0
//   (off) for profiles 0-1; particle density and shadow options by profile. An unknown GPU (any desktop GPU
//   behind ANGLE) is profile 1. The override can:
//     - set the GPU profile before the decisions (HostConfig::gpu_profile),
//     - replace the render scale afterwards (HostConfig::render_scale; removes the 1280 cap),
//     - set the anisotropy cap afterwards (HostConfig::aniso; the game clamps it to the device maximum).
#include <unordered_map>
#include "gl_state.h"
#include "gl_pcwater.h"
#include "fast_math.h"
#include <mutex>
#include <set>
#include <algorithm>
#include <cctype>
#include <atomic>
#include <unordered_set>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <array>
#include <thread>

#include "gl_bridge.h"
#include "gl_shadows.h"
#include "gl_ssao.h"
#include "guest_memory.h"
#include "host_config.h"
#include "android/android.h"
#include "imports.h"
#include "imports_internal.h"
#include "lifted_rt.h"
#include "camera_ground.h"
#include "results_swipe.h"
#include "trailer.h"
#include "obb_overlay.h"
#include "load_bar.h"

extern "C" {
extern void (*override_fn_004fa718)(CPUState* c);
void fn_005159ec_orig(CPUState* c);
void fn_00516148_orig(CPUState* c);
void fn_004fc778_orig(CPUState* c);
extern void (*override_fn_00516148)(CPUState* c);
extern void (*override_fn_004fc778)(CPUState* c);
void fn_003c139c_orig(CPUState* c);
void fn_00618f24_orig(CPUState* c);
extern void (*override_fn_00618f24)(CPUState* c);
extern void (*override_fn_003c139c)(CPUState* c);
extern void (*override_fn_005159ec)(CPUState* c);
void fn_00416af4_orig(CPUState* c);
extern void (*override_fn_00416af4)(CPUState* c);
void fn_00416cc0_orig(CPUState* c);
extern void (*override_fn_00416cc0)(CPUState* c);
void fn_00412aa4_orig(CPUState* c);
extern void (*override_fn_00412aa4)(CPUState* c);
void fn_004fa9dc_orig(CPUState* c);
extern void (*override_fn_004fa9dc)(CPUState* c);
void fn_00414898_orig(CPUState* c);
extern void (*override_fn_00414898)(CPUState* c);
void fn_00406ca0_orig(CPUState* c);
extern void (*override_fn_00406ca0)(CPUState* c);
void fn_00406cb0_orig(CPUState* c);
extern void (*override_fn_00406cb0)(CPUState* c);
void fn_00406d00_orig(CPUState* c);
extern void (*override_fn_00406d00)(CPUState* c);
void fn_0040b51c_orig(CPUState* c);
extern void (*override_fn_0040b51c)(CPUState* c);
extern void (*override_fn_00414dd0)(CPUState* c);
void fn_0041572c_orig(CPUState* c);
extern void (*override_fn_0041572c)(CPUState* c);
void fn_00413c88_orig(CPUState* c);
extern void (*override_fn_00413c88)(CPUState* c);
void fn_00347468_orig(CPUState* c);
extern void (*override_fn_00347468)(CPUState* c);
void fn_004bf428_orig(CPUState* c);
extern void (*override_fn_004bf428)(CPUState* c);
void fn_0034af20_orig(CPUState* c);
extern void (*override_fn_0034af20)(CPUState* c);
void fn_003fecb8_orig(CPUState* c);
extern void (*override_fn_003fecb8)(CPUState* c);
void fn_0050ae84_orig(CPUState* c);
extern void (*override_fn_0050ae84)(CPUState* c);
void fn_00573cd0_orig(CPUState* c);
extern void (*override_fn_00573cd0)(CPUState* c);
void fn_0037abc8_orig(CPUState* c);
extern void (*override_fn_0037abc8)(CPUState* c);
void fn_005287dc_orig(CPUState* c);
extern void (*override_fn_005287dc)(CPUState* c);
void fn_005953a8_orig(CPUState* c);
extern void (*override_fn_005953a8)(CPUState* c);
void fn_00596590_orig(CPUState* c);
extern void (*override_fn_00596590)(CPUState* c);
void fn_007266c8_orig(CPUState* c);
extern void (*override_fn_007266c8)(CPUState* c);
void fn_0070729c_orig(CPUState* c);
extern void (*override_fn_0070729c)(CPUState* c);
void fn_0050ce84_orig(CPUState* c);
extern void (*override_fn_0050ce84)(CPUState* c);
void fn_00542024_orig(CPUState* c);
extern void (*override_fn_00542024)(CPUState* c);
void fn_004ad078_orig(CPUState* c);
void fn_004830b0_orig(CPUState* c);
extern void (*override_fn_004830b0)(CPUState* c);
void fn_00583d08_orig(CPUState* c);
extern void (*override_fn_00583d08)(CPUState* c);
void fn_00583f28_orig(CPUState* c);
extern void (*override_fn_00583f28)(CPUState* c);
void fn_0045bcc4_orig(CPUState* c);
extern void (*override_fn_0045bcc4)(CPUState* c);
void fn_006aeaf0_orig(CPUState* c);
extern void (*override_fn_006aeaf0)(CPUState* c);
void fn_006aeb44_orig(CPUState* c);
extern void (*override_fn_006aeb44)(CPUState* c);
void fn_007af958_orig(CPUState* c);
extern void (*override_fn_007af958)(CPUState* c);
void fn_007afb08_orig(CPUState* c);
extern void (*override_fn_007afb08)(CPUState* c);
void fn_005443bc_orig(CPUState* c);
extern void (*override_fn_005443bc)(CPUState* c);
void fn_0049d404_orig(CPUState* c);
extern void (*override_fn_0049d404)(CPUState* c);
void fn_004bd26c_orig(CPUState* c);
extern void (*override_fn_004bd26c)(CPUState* c);
void fn_004bd480_orig(CPUState* c);
extern void (*override_fn_004bd480)(CPUState* c);
void fn_004efb50_orig(CPUState* c);
extern void (*override_fn_004efb50)(CPUState* c);
void fn_0049ce9c_orig(CPUState* c);
extern void (*override_fn_0049ce9c)(CPUState* c);
void fn_004eb58c_orig(CPUState* c);
extern void (*override_fn_004eb58c)(CPUState* c);
void fn_00495f00_orig(CPUState* c);
extern void (*override_fn_00495f00)(CPUState* c);
void fn_0051f5a0_orig(CPUState* c);
extern void (*override_fn_0051f5a0)(CPUState* c);
void fn_0058b094_orig(CPUState* c);
extern void (*override_fn_0058b094)(CPUState* c);
void fn_006287b8_orig(CPUState* c);
extern void (*override_fn_006287b8)(CPUState* c);
extern void (*override_fn_004ad078)(CPUState* c);
void fn_00490658_orig(CPUState* c);
extern void (*override_fn_00490658)(CPUState* c);
void fn_0049070c_orig(CPUState* c);
extern void (*override_fn_0049070c)(CPUState* c);
void fn_00499490_orig(CPUState* c);
extern void (*override_fn_00499490)(CPUState* c);
void fn_004bf9c8_orig(CPUState* c);
extern void (*override_fn_004bf9c8)(CPUState* c);
void fn_004bfff4_orig(CPUState* c);
void fn_00594718_orig(CPUState* c);
extern void (*override_fn_00594718)(CPUState* c);
void fn_0058b094_orig(CPUState* c);  // RaceHandler::StartRace
extern void (*override_fn_0058b094)(CPUState* c);
void fn_0040149c_orig(CPUState* c);  // TriggerPhantomManager::OnUpdate
extern void (*override_fn_0040149c)(CPUState* c);
void fn_00507ebc_orig(CPUState* c);  // GameState_RestartRace::OnEnter
extern void (*override_fn_00507ebc)(CPUState* c);
void fn_005843d0_orig(CPUState* c);
extern void (*override_fn_005843d0)(CPUState* c);
void fn_006d2088_orig(CPUState* c);
extern void (*override_fn_006d2088)(CPUState* c);
void fn_006e54d4_orig(CPUState* c);
extern void (*override_fn_006e54d4)(CPUState* c);
void fn_0062dd2c_orig(CPUState* c);
extern void (*override_fn_0062dd2c)(CPUState* c);
void fn_0035b174_orig(CPUState* c);
extern void (*override_fn_0035b174)(CPUState* c);
void fn_00583b00_orig(CPUState* c);
extern void (*override_fn_00583b00)(CPUState* c);
void fn_005758ac_orig(CPUState* c);
extern void (*override_fn_005758ac)(CPUState* c);
void fn_0055be0c_orig(CPUState* c);
extern void (*override_fn_0055be0c)(CPUState* c);
extern void (*override_fn_004bfff4)(CPUState* c);
extern void (*override_fn_00678708)(CPUState* c);
void fn_00455f2c_orig(CPUState* c);
extern void (*override_fn_00455f2c)(CPUState* c);
void fn_004c8a20_orig(CPUState* c);
extern void (*override_fn_004c8a20)(CPUState* c);
void fn_0049f7f0_orig(CPUState* c);
extern void (*override_fn_0049f7f0)(CPUState* c);
void fn_004bf1bc_orig(CPUState* c);
extern void (*override_fn_004bf1bc)(CPUState* c);
void fn_004bb2a8_orig(CPUState* c);
extern void (*override_fn_004bb2a8)(CPUState* c);
void fn_0049f438_orig(CPUState* c);
extern void (*override_fn_0049f438)(CPUState* c);
void fn_004c286c_orig(CPUState* c);
extern void (*override_fn_004c286c)(CPUState* c);
void fn_004a7898_orig(CPUState* c);
extern void (*override_fn_004a7898)(CPUState* c);
void fn_004a92c4_orig(CPUState* c);
void fn_004a8b2c_orig(CPUState* c);
extern void (*override_fn_004a92c4)(CPUState* c);
extern void (*override_fn_004a8b2c)(CPUState* c);
void fn_004c03c8_orig(CPUState* c);
extern void (*override_fn_004c03c8)(CPUState* c);
void fn_00543894_orig(CPUState* c);
extern void (*override_fn_00543894)(CPUState* c);
void fn_0049edd8_orig(CPUState* c);
extern void (*override_fn_0049edd8)(CPUState* c);
void fn_004acab0_orig(CPUState* c);
extern void (*override_fn_004acab0)(CPUState* c);
void fn_00424110_orig(CPUState* c);
extern void (*override_fn_00424110)(CPUState* c);
void fn_00424024_orig(CPUState* c);
extern void (*override_fn_00424024)(CPUState* c);
extern void (*override_fn_004930c4)(CPUState* c);
void fn_006d062c_orig(CPUState* c);
extern void (*override_fn_006d062c)(CPUState* c);
void fn_006f362c_orig(CPUState* c);
extern void (*override_fn_006f362c)(CPUState* c);
void fn_004c6668_orig(CPUState* c);
extern void (*override_fn_004c6668)(CPUState* c);
void fn_006b0e74_orig(CPUState* c);
extern void (*override_fn_006b0e74)(CPUState* c);
void fn_006b0fe4_orig(CPUState* c);
extern void (*override_fn_006b0fe4)(CPUState* c);
void fn_006b11e0_orig(CPUState* c);
extern void (*override_fn_006b11e0)(CPUState* c);
void fn_006b1350_orig(CPUState* c);
extern void (*override_fn_006b1350)(CPUState* c);
void fn_00501914_orig(CPUState* c);
extern void (*override_fn_00501914)(CPUState* c);
void fn_005771bc_orig(CPUState* c);
extern void (*override_fn_005771bc)(CPUState* c);
void fn_0057c484_orig(CPUState* c);
extern void (*override_fn_0057c484)(CPUState* c);
void fn_006d1148_orig(CPUState* c);
extern void (*override_fn_006d1148)(CPUState* c);
void fn_006d0f54_orig(CPUState* c);
extern void (*override_fn_006d0f54)(CPUState* c);
void fn_006d0d60_orig(CPUState* c);
extern void (*override_fn_006d0d60)(CPUState* c);
void fn_0050f0e0_orig(CPUState* c);
void fn_00414500_orig(CPUState* c);
extern void (*override_fn_00414500)(CPUState* c);
void fn_006e43b0_orig(CPUState* c);
extern void (*override_fn_006e43b0)(CPUState* c);
void fn_006e4484_orig(CPUState* c);
extern void (*override_fn_006e4484)(CPUState* c);
extern void (*override_fn_0050f0e0)(CPUState* c);
void fn_003681b8_orig(CPUState* c);
extern void (*override_fn_003681b8)(CPUState* c);
void fn_00361f70_orig(CPUState* c);
extern void (*override_fn_00361f70)(CPUState* c);
void fn_006066d4_orig(CPUState* c);
extern void (*override_fn_006066d4)(CPUState* c);
void fn_004b1fe4_orig(CPUState* c);
extern void (*override_fn_004b1fe4)(CPUState* c);
void fn_004ab238_orig(CPUState* c);
extern void (*override_fn_004ab238)(CPUState* c);
void fn_006217e4_orig(CPUState* c);
extern void (*override_fn_006217e4)(CPUState* c);
extern void (*override_fn_004930f0)(CPUState* c);
void fn_0057b724_orig(CPUState* c);
void fn_0057b7c0_orig(CPUState* c);
void fn_0057d10c_orig(CPUState* c);
void fn_00538d30_orig(CPUState* c);
void fn_0053bcac_orig(CPUState* c);
void fn_00584c70_orig(CPUState* c);
extern void (*override_fn_0057b724)(CPUState* c);
extern void (*override_fn_0057b7c0)(CPUState* c);
extern void (*override_fn_0057d10c)(CPUState* c);
extern void (*override_fn_00538d30)(CPUState* c);
extern void (*override_fn_0053bcac)(CPUState* c);
extern void (*override_fn_00584c70)(CPUState* c);
void fn_0057b668_orig(CPUState* c);
extern void (*override_fn_0057b668)(CPUState* c);
void fn_004908b4_orig(CPUState* c);
extern void (*override_fn_004908b4)(CPUState* c);
void fn_004bf208_orig(CPUState* c);
extern void (*override_fn_004bf208)(CPUState* c);
void fn_004a0504_orig(CPUState* c);
extern void (*override_fn_004a0504)(CPUState* c);
void fn_004a04d0_orig(CPUState* c);
extern void (*override_fn_004a04d0)(CPUState* c);
void fn_006d471c_orig(CPUState* c);
extern void (*override_fn_006d471c)(CPUState* c);
void fn_006d0204_orig(CPUState* c);
void fn_006d157c_orig(CPUState* c);
void fn_004554c4_orig(CPUState* c);
extern void (*override_fn_004554c4)(CPUState* c);
void fn_004552e4_orig(CPUState* c);
extern void (*override_fn_004552e4)(CPUState* c);
void fn_005365fc_orig(CPUState* c);
extern void (*override_fn_005365fc)(CPUState* c);
void fn_00530c58_orig(CPUState* c);
extern void (*override_fn_00530c58)(CPUState* c);
void fn_00365b68_orig(CPUState* c);
extern void (*override_fn_00365b68)(CPUState* c);
extern void (*override_fn_006d157c)(CPUState* c);

extern void (*override_fn_006d0204)(CPUState* c);
void fn_006b00d4_orig(CPUState* c);
extern void (*override_fn_006b00d4)(CPUState* c);
void fn_006d4e70_orig(CPUState* c);
extern void (*override_fn_006d4e70)(CPUState* c);
void fn_006d1bd0_orig(CPUState* c);
extern void (*override_fn_006d1bd0)(CPUState* c);
void fn_006d09f4_orig(CPUState* c);
extern void (*override_fn_006d09f4)(CPUState* c);
void fn_0039a638_orig(CPUState* c);
void fn_0057b418_orig(CPUState* c);
void fn_005a00b0_orig(CPUState* c);
extern void (*override_fn_005a00b0)(CPUState* c);
extern void (*override_fn_0057b418)(CPUState* c);
extern void (*override_fn_0039a638)(CPUState* c);
void fn_006d4884_orig(CPUState* c);
extern void (*override_fn_006d4884)(CPUState* c);
void fn_006d03a8_orig(CPUState* c);
extern void (*override_fn_006d03a8)(CPUState* c);
void fn_006d0520_orig(CPUState* c);
extern void (*override_fn_006d0520)(CPUState* c);
}

namespace guest {
void boost_loaded_init(CPUState* c);  // Boost Challenge pad lamps (defined by switch_group_on)
void boost_destroy(CPUState* c);
extern GuestMemory* g_threads_mem;
namespace {

// Globals of this library build (guest address = ELF vaddr + 0x10000; names from .dynsym, checked by
// tools/check_overrides.py)
constexpr uint32_t kProfileGPU = 0x00948650;     // SlRenderer_Platform::_Profile_GPU (int)
constexpr uint32_t kRenderSettings = 0x00975038; // SeWindowNode_Platform::ms_RenderSettings (+0: float scale)

void make_hw_decisions(CPUState* c) {
    const HostConfig& cfg = host_config();
    uint32_t params = c->r[0];
    uint32_t game_profile = ld32(kProfileGPU);
    if (cfg.gpu_profile >= 0)
        st32(kProfileGPU, (uint32_t)cfg.gpu_profile);
    fn_0034af20_orig(c);  // returns to the caller's lr; registers stay as the original left them
    float game_scale = f32_of(ld32(kRenderSettings)), game_aniso = f32_of(ld32(params));
    if (cfg.render_scale > 0) {
        // the pixel budget (owner, 2026-11-17: the phone's larger screen at 70 % rendered 2000x1408 = 2.8 MP - twice the small
        // screen's, frames 24-30 ms against 25, thermal fair after 8 min): the scale lowered to keep window x scale^2 under
        // render_mp_cap megapixels (MAX RENDER RES; 0 = off)
        float scale = cfg.render_scale;
        const double px = (double)cfg.width * (double)cfg.height;
        if (cfg.render_mp_cap > 0.0f && px > 0.0) {
            const float cap = (float)std::sqrt(cfg.render_mp_cap * 1.0e6 / px);
            if (cap < scale) scale = std::max(cap, 0.2f);
        }
        st32(kRenderSettings, bits_f32(scale));
        char cb[200];
        std::snprintf(cb, sizeof cb, "[hw] render scale %.2f (setting %.2f, cap %.2f MP, window %dx%d -> %.0fx%.0f)\n", scale,
                      cfg.render_scale, cfg.render_mp_cap, cfg.width, cfg.height, cfg.width * scale, cfg.height * scale);
        host_log(cb);
    }
    if (cfg.aniso > 0)
        st32(params, bits_f32((float)cfg.aniso));
    char buf[200];
    std::snprintf(buf, sizeof buf, "[hw] GPU profile %u -> %u, render scale %.3f -> %.3f, anisotropy cap %.0f -> %.0f\n",
                  game_profile, ld32(kProfileGPU), game_scale, f32_of(ld32(kRenderSettings)), game_aniso,
                  f32_of(ld32(params)));
    host_log(buf);
}

// SiffRendererEm::Initialise()  vaddr 0x3eecb8: maps the SumoTool UI canvas (1024 x 768) onto the display
// and stores the mapping in SceneManager::m_SumoToolChopSides {offset x, offset y, width, height} in
// thousandths of the screen. The game uses scale = min(dispH / 768, dispW / 1024) + 0.1: the extra 0.1
// enlarges the UI by chopping the canvas's empty top/bottom margins on phone screens, but on a 4:3 screen it
// also chops the left and right edges (back button, shop, Options). With HostConfig::ui_fit the scale is
// min(dispH / 768 + 0.1, dispW / 1024): same as the game whenever the sides fit (every aspect wider than
// about 4:3 + 0.1), never wider than the screen otherwise.
constexpr uint32_t kChopSides = 0x00AA03E0;    // SceneManager::m_SumoToolChopSides
constexpr uint32_t kScreenW = 0x009DCBAC;      // g_AndroidScreenWidth (float)
constexpr uint32_t kScreenH = 0x009DCBA8;      // g_AndroidScreenHeight (float)
constexpr uint32_t kDisplayW = 0x009DCBA4;     // g_AndroidDisplayWidth (float)
constexpr uint32_t kDisplayH = 0x009DCBA0;     // g_AndroidDisplayHeight (float)

void siff_initialise(CPUState* c) {
    fn_003fecb8_orig(c);
    float sw = f32_of(ld32(kScreenW)), sh = f32_of(ld32(kScreenH));
    float dw = f32_of(ld32(kDisplayW)), dh = f32_of(ld32(kDisplayH));
    if (sh > sw) return;  // portrait: leave the game's mapping alone
    float scale = std::min(dh / 768.0f + 0.1f, dw / 1024.0f);
    float cw = scale * 1024.0f, ch = scale * 768.0f;
    float old[4];
    for (int i = 0; i < 4; ++i) old[i] = f32_of(ld32(kChopSides + 4 * i));
    st32(kChopSides + 0, bits_f32(-0.5f * (1000.0f / sw) * (cw - sw)));
    st32(kChopSides + 4, bits_f32(-0.5f * (1000.0f / sh) * (ch - sh)));
    st32(kChopSides + 8, bits_f32(1000.0f / sw * cw));
    st32(kChopSides + 12, bits_f32(1000.0f / sh * ch));
    char buf[200];
    std::snprintf(buf, sizeof buf, "[ui] canvas fit %.0fx%.0f: chop {%.1f %.1f %.1f %.1f} -> {%.1f %.1f %.1f %.1f}\n", sw, sh,
                  old[0], old[1], old[2], old[3], f32_of(ld32(kChopSides)), f32_of(ld32(kChopSides + 4)),
                  f32_of(ld32(kChopSides + 8)), f32_of(ld32(kChopSides + 12)));
    host_log(buf);
}

// HUD::HUDManager::SetupAspectAnchors()  vaddr 0x4fae84: chooses one of three HUD layouts (keyframes) from
// m_Aspects = {3:2, 4:3, 16:9}, taking the closest aspect that is at least as wide as the screen. On a screen
// wider than 16:9 nothing qualifies, every anchor stays at (0, 0) and the HUD clusters collapse (position/lap
// inset, item and drift buttons gone). With HostConfig::ui_fit: run it as if the screen were 16:9, then move
// the anchors that sit at the left/right edges (x < 0.25 or > 0.75 in canvas units) outward by the extra
// half-width, keeping their 16:9 margin to the screen edge, and apply them with AdjustAnchor.
constexpr uint32_t kAspect = 0x0099379C;          // g_fControlSchemeDeviceAspectRatio (float)
constexpr uint32_t kHudAnchors = 0x00994948;      // HUD::HUDManager::m_Anchors (8 x {object id, x, y})
constexpr uint32_t kHudAdjustAnchor = 0x0050AD38;   // HUD::HUDManager::AdjustAnchor(unsigned, float, float)
constexpr uint32_t kHudRefreshClusters = 0x0050ADF0; // HUD::HUDManager::RefreshAnchorAdjustForClusterOptions()
constexpr int kHudAnchorCount = 8;

// Safe area (HostConfig::safe_left/right, pixels; notches): the left/right edge anchors are additionally moved
// inward by the inset, at any aspect.
void hud_setup_aspect_anchors(CPUState* c) {
    const HostConfig& cfg = host_config();
    uint32_t self = c->r[0];
    uint32_t aspect_bits = ld32(kAspect);
    float aspect = f32_of(aspect_bits);
    const float k169 = 16.0f / 9.0f;
    bool wide = aspect > k169 + 1e-3f;
    if (!wide && cfg.safe_left <= 0 && cfg.safe_right <= 0) {
        fn_0050ae84_orig(c);
        return;
    }
    if (wide) st32(kAspect, bits_f32(k169));
    fn_0050ae84_orig(c);
    st32(kAspect, aspect_bits);
    float w = f32_of(ld32(kScreenW)), h = f32_of(ld32(kScreenH));
    float scale = std::min(h / 768.0f + 0.1f, w / 1024.0f);
    float px = 1.0f / (1024.0f * scale);  // one screen pixel in canvas units
    float delta = wide ? 0.5f * (w - h * k169) * px : 0.0f;
    float move_left = delta - cfg.safe_left * px, move_right = delta - cfg.safe_right * px;
    int moved = 0;
    for (int i = 0; i < kHudAnchorCount; ++i) {
        uint32_t e = kHudAnchors + 12 * (uint32_t)i;
        float x = f32_of(ld32(e + 4));
        if (x < 0.25f || x > 0.75f) {
            st32(e + 4, bits_f32(x < 0.25f ? x - move_left : x + move_right));
            ++moved;
        }
        guest_invoke(c, kHudAdjustAnchor, {self, (uint32_t)i, 0, 0});
    }
    guest_invoke(c, kHudRefreshClusters, {self});  // re-applies the controller-cluster offset of anchor 5
    char buf[200];
    std::snprintf(buf, sizeof buf, "[ui] HUD anchors for aspect %.3f: %s layout, %d edge anchors moved by %.3f (left) / %.3f (right)\n",
                  aspect, wide ? "16:9" : "game's", moved, move_left, move_right);
    host_log(buf);
}

// Racer::HandleInputStunt(int dir): called every frame by the human (BehaviourHuman::UpdateControls) and AI
// behaviours with -1 or a direction 0-3; RacerStunt re-arms only after a -1, and a second request in the first part
// of a roll (Racer::GetCanTriggerStunt false) fails the stunt (RacerStunt::OnFaliedStunt(1, 0)).
// Swipe fix (HostConfig::stunt_swipe_fix): the touch swipe recogniser (ControlScheme, vaddr 0x44aca4, type-5 touch
// defs) measures the drag in screen pixels, emits 1.0 when it passes its threshold and then restarts the drag
// (SlSingleTouchTracker::ResetDrag), so one swipe that keeps travelling fires again two updates later. On a
// ~460 ppi phone an ordinary swipe crosses the threshold more than once (device logs: "3, -1, 3" one update
// apart, then the stunt fails). The fix drops a human pulse in the same direction as the last accepted one when no
// finger has gone down since (the same drag); a second swipe (lift, touch, swipe) always passes, however quick, and
// direction changes always pass. (Was: within 250 ms of the last accepted one, which also dropped a quick second trick
// off one jump - owner, 2026-11-07: swipes after a ramp sometimes not registered.)
// Return address of the human's call in BehaviourHuman::UpdateControls (bl at 0x4837e4):
constexpr uint32_t kHumanStuntCallReturn = 0x004837e8;

extern std::atomic<uint32_t> g_startlap_racer;
// SAART_SHOWOFF=s (the Mac bench, trailer drives; owner, 2026-12-26: "show off with drifting and stunts"): the player's racer, driven by the
// AI, takes a stunt whenever it can be finished s seconds before the predicted landing (racer +0xb358; the AI's own margin is 0.5-1.2 s
// and more conditions); a plane rolls every few seconds. The AI asks every step (-1 none); its own stunts are left out.
void show_off(CPUState* c, uint32_t racer, float margin) {
    if (racer != g_startlap_racer.load()) return;
    const uint32_t r0 = c->r[0], lr = c->r[14];
    auto f = [&](uint32_t fn) { const uint32_t u = guest_invoke(c, fn, {racer}); float x; std::memcpy(&x, &u, 4); return x; };
    static double plane_next = 0;
    static int n = 0, landed = 0, asked = 0;
    static uint32_t dir = 0;
    const double now = gl_frame_count() / 60.0;
    int want = -1;
    const uint32_t mode = ld32(racer + 0x9d88);
    if (guest_invoke(c, 0x00576424, {racer}) && !guest_invoke(c, 0x005762b4, {racer})) {  // Racer::GetCanTriggerStunt, GetIsPerformingStunt
        if (mode == 1) {  // (1 the plane: rolls; 2 the boat: its jumps, as the car)
            if (plane_next == 0) plane_next = now + 2;
            if (now >= plane_next) want = 2 + n % 2, plane_next = now + 3;
        } else {
            const float left = f32_of(ld32(racer + 0xb358)), takes = f(0x005785cc);  // to the landing; Racer::GetStuntTimeRemaining (a whole one before it starts)
            // (one a jump: each further one, the AI's own too, takes 28 % of the speed: 65 -> 47 m/s)
            static int jump = 0;  // stunts this jump
            static const int most = std::getenv("SAART_SHOWOFF_MOST") ? std::atoi(std::getenv("SAART_SHOWOFF_MOST")) : 1;
            const float air = f(0x00575a78);
            if (air <= 0.0f) jump = 0;
            if (air > 0.08f && takes <= 0.0f && left > margin && jump < most) want = "3021"[dir++ % 4] - '0', ++jump;
            if (want >= 0) host_log("[showoff] landing in " + std::to_string(left) + " s, a stunt takes " + std::to_string(takes) + "\n");
        }
    }
    const int ok = (int)guest_invoke(c, 0x005761c0, {racer}), tried = (int)guest_invoke(c, 0x0057649c, {racer});
    if (ok != landed || tried != asked) landed = ok, asked = tried, host_log("[showoff] stunts landed " + std::to_string(ok) + ", attempted " + std::to_string(tried) + "\n");
    c->r[0] = r0, c->r[14] = lr, c->r[1] = (uint32_t)want;
    if (want >= 0) ++n, host_log("[showoff] stunt " + std::to_string(want) + ", vehicle " + std::to_string(mode) + "\n");
}
// The plane: its AI never asks for a stunt, so this runs from the racer's own update instead (none asked between the rolls: a new one needs that)
void show_off_plane(CPUState* c, uint32_t racer) {
    static const bool on = std::getenv("SAART_SHOWOFF") != nullptr;
    if (!on || ld32(racer + 0x9d88) != 1) return;
    CPUState keep = *c;
    c->r[0] = racer, c->r[1] = 0xffffffffu;
    show_off(c, racer, 0);
    trailer::stunt_input(racer, c->r[1]);
    c->r[0] = racer;
    fn_00573cd0_orig(c);
    *c = keep;
}
void handle_input_stunt(CPUState* c) {
    const HostConfig& cfg = host_config();
    uint32_t racer = c->r[0];
    int dir = (int)c->r[1];
    // (not with a controller - owner, 2026-11-28: "some stunt flicks didnt register"; log: 4 of 9 'up' stunts "dropped (the
    // same drag)" - no finger goes down between stick flicks, and a stick flick fires once per push)
    if (cfg.stunt_swipe_fix && c->r[14] == kHumanStuntCallReturn && !gl_gamepad_connected()) {
        struct Swipe {
            int prev = -1, accepted = -1;
            bool dropping = false;  // inside a dropped pulse: hold -1 until the input returns to -1
            uint32_t downs = 0;     // android::touch_down_count() when the last pulse was accepted
        };
        static std::map<uint32_t, Swipe> swipes;
        Swipe& sw = swipes[racer];
        int raw = dir;
        if (raw < 0) {
            sw.dropping = false;
        } else if (sw.prev < 0) {  // a new pulse
            const uint32_t downs = android::touch_down_count();
            static int logged = 0;
            if (raw == sw.accepted && downs == sw.downs) {
                sw.dropping = true;
                if (logged++ < 400) host_log("[stunt] swipe " + std::to_string(raw) + " dropped (the same drag)\n");
            } else {
                sw.accepted = raw;
                sw.downs = downs;
                if (logged++ < 400) host_log("[stunt] swipe " + std::to_string(raw) + " accepted\n");
            }
        }
        if (sw.dropping) dir = -1;
        sw.prev = raw;
        c->r[1] = (uint32_t)dir;
    }
    if (static const char* so = std::getenv("SAART_SHOWOFF"); so) show_off(c, racer, (float)std::atof(so));
    trailer::stunt_input(racer, c->r[1]);
    fn_00573cd0_orig(c);
}

// SlClock::GetElapsedTimeInSeconds(SlHiResPlatformTime& t)  vaddr 0x36abc8, used only by SeClockManager (game frame
// time): t = {sec, nsec} of the previous call; it reads clock_gettime(CLOCK_MONOTONIC), stores the new time in t,
// and returns (and stores at t+8) the difference converted to WHOLE milliseconds (64-bit integer division by
// 1e6, truncating) / 1000. At 60 Hz every frame counts as 16 ms instead of 16.67, so the game runs ~4% slower than
// real time and the 30 Hz physics accumulator holds a state for 3 frames instead of 2 about 2.5 times a second.
// HostConfig::exact_clock: the same, without the truncation. Same time base as the clock_gettime import
// (imports.cpp: steady_clock).
void exact_elapsed_time(CPUState* c) {
    uint32_t t = c->r[0];
    int64_t prev = (int64_t)(int32_t)ld32(t) * 1000000000 + (int32_t)ld32(t + 4);
    int64_t now =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    st32(t, (uint32_t)(now / 1000000000));
    st32(t + 4, (uint32_t)(now % 1000000000));
    float secs = (float)((double)(now - prev) / 1e9);
    // FPS 60 in a race (owner, 2026-11-18: "the frame rate jumps around crazy even up to 150 and the game feels jerky"): the
    // physics step is 1/60 s, one display refresh, so a frame measured a little short of it took no step; a racing frame
    // that does not advance is not presented (gles_host g_skip_present, the 11-08 flicker fix), so it did not wait for the
    // display either - the game spun through such frames (counted by the FPS overlay) and the real ones landed off the
    // display's beat. Now the frame time is whole refreshes: n = round((measured + carry) / (1/60)), 0 to 4; the carry
    // (within +-1 refresh) keeps game time on real time. (At least 1 a frame ran the game 1.5x fast while the physics
    // was still at 1/40 - unpresented frames came at ~90 a second; the cause, the stale step, is fixed in physics_time_step.)
    const HostConfig& hc = host_config();
    // Every FPS choice the same way (owner, 2026-11-28: FPS 30 "displayed 38fps", then 45-48, and "physics got wonky": at 30
    // the clock was not in whole steps - a frame measured short of 1/30 took no step, was not presented (2100 such frames a
    // race), so did not wait for the display: the game spun ~47 frames a second, 30 of them shown, motion uneven). One
    // physics step = 1 / FPS (physics_time_step), so whole steps here = every frame advances, is shown and waits.
    const long rfq = std::lround(hc.race_fps);
    if (hc.racing_now && rfq >= 20 && secs > 0.0f && secs < 0.5f) {
        const double q = 1.0 / (double)rfq;
        static double carry = 0.0;
        const double raw = secs;
        int n = (int)std::floor((raw + carry) / q + 0.5);
        // at least 1 (owner, 2026-11-18: uneven pacing - [pace] '0: 69' per 10 s after a slow frame): a frame handed 0 s does
        // not advance the game. The carry takes the short frame's debt (down to -1 refresh), so game time stays on real time.
        n = n < 1 ? 1 : n > 4 ? 4 : n;
        carry = std::clamp(raw + carry - n * q, -q, q);
        secs = (float)(n * q);
        // checker: every 10 s, the frames, their step counts and the measured intervals
        static int frames = 0, steps[5] = {0, 0, 0, 0, 0}, early = 0;
        static double lo = 1e9, hi = 0.0, sum = 0.0;
        static auto window = std::chrono::steady_clock::now();
        ++frames, ++steps[n], sum += raw, lo = std::min(lo, raw), hi = std::max(hi, raw);
        if (raw < 0.5 * q) ++early;
        const auto wnow = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(wnow - window).count() >= 10.0) {
            char b[240];
            std::snprintf(b, sizeof b, "[pace] FPS %ld: %d frames in 10 s; refreshes per frame 0: %d, 1: %d, 2: %d, 3+: %d; measured %.1f / %.1f / %.1f ms "
                          "(min / mean / max), %d under %.0f ms\n", rfq, frames, steps[0], steps[1], steps[2], steps[3] + steps[4], lo * 1e3,
                          sum / frames * 1e3, hi * 1e3, early, 0.5 * q * 1e3);
            host_log(b);
            frames = early = 0, steps[0] = steps[1] = steps[2] = steps[3] = steps[4] = 0, lo = 1e9, hi = sum = 0.0, window = wnow;
        }
    }
    {   // checker (owner, 2026-11-30: the carousel still spins at a low rate at the race start - '[spin]': its rotation changes
        // on 39-52 of 60 frames for ~5 s while the camera changes on all): per game clock (its time record t), the calls and
        // the seconds handed out each second, and how many calls got under half a refresh - the first 20 s of each race
        static std::map<uint32_t, std::array<double, 3>> per;  // t -> calls, seconds, short calls
        static auto w0 = std::chrono::steady_clock::now();
        static int lines = 0;
        static bool was_racing = false;
        if (hc.racing_now && !was_racing) lines = 0, per.clear(), w0 = std::chrono::steady_clock::now();
        was_racing = hc.racing_now;
        if (hc.racing_now && lines < 20) {
            auto& e = per[t];
            e[0] += 1, e[1] += secs, e[2] += secs < 0.5f / 60.0f ? 1 : 0;
            const auto wn = std::chrono::steady_clock::now();
            if (std::chrono::duration<double>(wn - w0).count() >= 1.0) {
                std::string m = "[clock] last second:";
                for (const auto& kv : per) {
                    char b[96];
                    std::snprintf(b, sizeof b, " clock %08x %.0f calls %.3f s (%.0f short);", kv.first, kv.second[0], kv.second[1], kv.second[2]);
                    m += b;
                }
                host_log(m + "\n");
                per.clear(), w0 = wn, ++lines;
            }
        }
    }
    st32(t + 8, bits_f32(secs));
    c->r[0] = bits_f32(secs);
    c->r[15] = c->r[14];  // return (replaces the whole function)
}

// SlPhysicsManager::DoTimeStep(float dt, int steps)  vaddr 0x7166c8: fixed-step accumulator. Step = +0x8 * +0xc
// (the constructor sets +0x8 = 1/30 s, +0xc = 1.0); runs floor((leftover + dt) / step) steps, at most +0x24 (= 2,
// when +0x30) per call, and keeps the remainder in +0x10. Nothing interpolates between steps, so at 60 fps cars and
// the chase camera move every other frame. HostConfig::physics_hz: step = 1 / physics_hz, and the per-call cap is
// scaled so the catch-up limit stays at 2/30 s of game time.
bool g_physics_recheck = false;  // set at each track load: the physics step follows the FPS choice
uint32_t g_physics_cap0 = 0;      // the game's own max steps per frame (at its 1/30 s step)
void physics_time_step(CPUState* c) {
    const HostConfig& cfg = host_config();
    uint32_t self = c->r[0];
    float game_step = f32_of(ld32(self + 0x8));
    // One physics step per frame at every FPS setting: 1/30 s at 30 (the game's own), 1/40 at 40, 1/60 at 60. (Owner,
    // 2026-11-14: flight "hardly turns" and the CPU racers lose the course on NiGHTS, All-Star flight everywhere - "fine at
    // 60 fps, 30 and 40 had the issue". At 30 the steps were 1/60 (2 a frame), at 40 1/120 (3 a frame): steering is set
    // once a game frame and spread over the steps, so with 2-3 steps a frame much of each turn was lost - [fly] at 40 fps
    // measured 126 deg/s per unit stick for Sonic on NiGHTS. The 1/120 at 40 was against judder (1/60 steps gave a 25 ms
    // frame 1 or 2 by turns, 2026-11-12); 1/40 gives exactly one a frame, so no judder either.) Chosen as the race's
    // physics manager starts.
    const int rf = (int)std::lround(cfg.race_fps);
    // (every FPS choice: 45 / 50 / 120 added, owner 2026-11-28; 60 = physics_hz as before)
    // (LIGHT DEBUG 19 'PHYSICS 30 (TEST)': the game's own 1/30 step for the next race - owner, 2026-12-01, Burning Rangers: the
    // kart bounces up the spiral climb at about -70 62 -20 ('[jump]' twice in a row there in every log, all at 1/60), the PC
    // drives it smoothly; a comparison race at 1/30)
    const bool orig30 = std::lround(host_config().light_debug) == 19;
    const float hz = orig30 ? 30.0f : cfg.physics_hz > 0 ? (rf >= 20 && rf != 60 ? (float)rf : cfg.physics_hz) : cfg.physics_hz;
    // (owner, 2026-11-18: FPS 60 "jumps up to 150" / then ran super fast: the step was chosen once, when the manager first
    // ran - the app had started at FPS 40, so after switching to 60 the physics stayed at 1/40 s: 2 steps per 3 frames at 60,
    // every third frame did not advance, was not presented and did not wait for the display. Now the step follows the FPS
    // choice at every track load (g_physics_recheck, create_track) as well as the first time.)
    // first = a manager not set up yet. (Was: its step still 1/30 - at FPS 30, where 1/30 is the choice, every frame
    // counted as first: set again and logged each frame, owner 2026-11-28 log)
    static uint32_t set_up = 0;
    const bool first = self != set_up;
    if (first) set_up = self, g_physics_cap0 = std::fabs(game_step - 1.0f / 30.0f) < 1e-6f ? ld32(self + 0x24) : g_physics_cap0;
    if (hz > 0 && (first || (g_physics_recheck && std::fabs(game_step - 1.0f / hz) > 1e-7f))) {
        g_physics_recheck = false;
        float step = 1.0f / hz;
        uint32_t cap = ld32(self + 0x24), new_cap = cap;
        if (g_physics_cap0 == 2) new_cap = (uint32_t)std::lround(2 * (1.0f / 30.0f) / step);
        st32(self + 0x8, bits_f32(step));
        st32(self + 0x24, new_cap);
        char buf[160];
        std::snprintf(buf, sizeof buf, "[physics] manager %08x: step 1/%.0f -> 1/%.0f s (FPS %d), max steps per frame %u -> %u\n", self,
                      1.0f / game_step, hz, rf, cap, new_cap);
        host_log(buf);
    }
    PerfScope perf(kPerfPhysics);
    fn_007266c8_orig(c);
}

// CarPhysics::UpdateSetup(unsigned)  vaddr 0x6f729c copies the car setup's sub-step count (setup+0x594) into the
// body (+0x2c4); SlPhysicsManager::Integrate integrates each body that many times per physics step (step / n each).
// Racer::UpdateCarSetup (vaddr 0x5671bc) computes the count as (int)(physics step / (1/30)): 1 at the game's 1/30 s
// step, but 0 at 1/60, so cars were never integrated and did not move. With HostConfig::physics_hz the count is
// raised to at least 1 (sub-steps of at most 1/30 s, as the formula intends), in the setup before UpdateSetup runs and in
// the body after.
void physics_car_setup(CPUState* c) {
    uint32_t body = c->r[0];
    // Raise the count in the setup first: UpdateSetup copies it to the body and then, before returning, runs the
    // car's rolling road (CarRollingRoad at +0x32c, vaddr 0x6f71e4) with it. The rolling road builds the AI's low-LOD
    // drive-force curves by integrating the car n times per step; with n = 0 the curves were all zero and AI cars in
    // low LOD got no drive force (device logs: curves 0.0 at 60 Hz, 6000-24000 at 30 Hz).
    uint32_t setup = ld32(body + 0x314);
    if (setup && (int32_t)ld32(setup + 0x594) < 1) st32(setup + 0x594, 1);
    // SAART+ diagnostic (owner, 2026-11-03: race-start hitch; stall snapshot 2026-11-01 caught the rolling road): the
    // time of each setup update (rolling road included), logged when over 2 ms
    const auto t0 = std::chrono::steady_clock::now();
    fn_0070729c_orig(c);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (ms > 2.0) {
        static int logged = 0;
        if (logged++ < 200) {
            char b[120];
            std::snprintf(b, sizeof b, "[setup] frame %llu car body %08x: UpdateSetup %.1f ms\n", (unsigned long long)gl_frame_count(), body, ms);
            host_log(b);
        }
    }
    if ((int32_t)ld32(body + 0x2c4) < 1) st32(body + 0x2c4, 1);
}

// Race-start hitch (owner, 2026-11-03; measured: [setup] + [hitch], frames 1897 / 2352 / 3459): Racer::UpdateVehicleSetups
// rebuilds a racer's car, boat and plane setups when its stored class (racer +0x9d90, read only here) differs from
// Racer::GetVehicleClass, and the car's rebuild runs the rolling road (a dyno simulation, 8-13 ms). When the game-wide
// class changes, all 8 racers do this in one frame: 73-95 ms. Here at most one racer rebuilds every kSetupGap frames: the
// others see "no change" this call (the stored class set for the call, then put back) and try again on later updates, so
// every racer still gets the same rebuild, up to ~24 frames late.
// The same from RaceHandler::Update (0x579fe4, return address 0x579fe8): Racer::ApplyUpgradeStat sets
// RaceHandler::m_bUpdateVehicles, and a second later every racer's setups are rebuilt in one loop (every ~12 s in a race,
// 71-72 ms). A car rebuild called from that loop is queued, and the racer runs it in its own update, the place the class
// path above runs it from; the boat and plane rebuilds, which are cheap, stay in the loop.
constexpr uint32_t kRacerClass = 0x9d90, kGetVehicleClass = 0x0056fe1c, kUpdateCarSetup = 0x005771bc, kFromRaceHandler = 0x00579fe8;
constexpr uint64_t kSetupGap = 3;
uint64_t g_setup_last = 0;
std::vector<uint32_t> g_setup_queue;  // racers whose car rebuild is waiting (game thread: RaceHandler and Racer updates)
bool setup_turn(uint64_t now) { return !g_setup_last || now < g_setup_last || now - g_setup_last >= kSetupGap; }
// The difficulties' speeds (owner, 2026-12-26: "i want to make the Expert multiplier even faster", then "Bump the previous difficulties to the next stage
// up. Easy mode was way too slow"). RacerParams.xml's VehicleClass tables, five floats each (C, B, A, AllStar, Arena = Easy, Normal, Hard, Expert,
// battles), scale every racer's top speed, the player's too: cars +0x2c0, boats +0x2d4, planes +0x2e8 of GameDatabase::m_pRacerParams. Easy, Normal and
// Hard each get the game's value of the class above, Expert its own times the EXPERT SPEED setting; battles stay. Set before the setups that read them.
void class_speeds() {
    const uint32_t p = ld32(0x00a5ca14);
    if (!p) return;
    static const uint32_t at[3] = {0x2c0, 0x2d4, 0x2e8};
    static const float base[3][4] = {{0.75f, 0.86f, 0.98f, 1.10f}, {0.77f, 0.88f, 1.00f, 1.12f}, {0.75f, 0.88f, 1.00f, 1.10f}};  // cars, boats, planes
    static float now[3][4] = {};
    const float k = host_config().expert_speed / 1.10f;
    bool changed = false;
    for (int t = 0; t < 3; ++t)
        for (int i = 0; i < 4; ++i) {
            const uint32_t a = p + at[t] + 4 * i, u = ld32(a);
            float v, w = i < 3 ? base[t][i + 1] : base[t][3] * k;
            std::memcpy(&v, &u, 4);
            if (v == w) continue;
            if (std::fabs(v - base[t][i]) > 0.0005f && v != now[t][i]) continue;  // (not the game's value nor ours: left alone)
            uint32_t b;
            std::memcpy(&b, &w, 4);
            st32(a, b), now[t][i] = w, changed = true;
        }
    if (!changed) return;
    std::string m = "[classspeed] Easy Normal Hard Expert battle -";
    for (int t = 0; t < 3; ++t) {
        m += t == 0 ? " cars" : t == 1 ? "; boats" : "; planes";
        for (uint32_t i = 0; i < 5; ++i) {
            const uint32_t u = ld32(p + at[t] + 4 * i);
            float v;
            std::memcpy(&v, &u, 4);
            char b[24];
            std::snprintf(b, sizeof b, " %.3f", v);
            m += b;
        }
    }
    host_log(m + "\n");
}
void racer_update_car_setup(CPUState* c) {
    class_speeds();
    if (c->r[14] == kFromRaceHandler) {
        if (std::find(g_setup_queue.begin(), g_setup_queue.end(), c->r[0]) == g_setup_queue.end() && g_setup_queue.size() < 32)
            g_setup_queue.push_back(c->r[0]);
        c->r[15] = c->r[14];  // return
        return;
    }
    fn_005771bc_orig(c);
}
void racer_update_vehicle_setups(CPUState* c) {
    class_speeds();
    static int logged = 0;
    const uint32_t racer = c->r[0], stored = ld32(racer + kRacerClass);
    const uint32_t cur = guest_invoke(c, kGetVehicleClass, {racer});
    c->r[0] = racer;
    const uint64_t now = gl_frame_count();
    bool defer = false;
    if (stored != cur) {
        defer = !setup_turn(now);
        if (!defer) {
            g_setup_last = now;
            auto it = std::find(g_setup_queue.begin(), g_setup_queue.end(), racer);  // this rebuild covers a queued one
            if (it != g_setup_queue.end()) g_setup_queue.erase(it);
            if (logged++ < 100) {
                char b[100];
                std::snprintf(b, sizeof b, "[setup] frame %llu racer %08x class %d -> %d\n", (unsigned long long)now, racer, (int)stored, (int)cur);
                host_log(b);
            }
        }
    } else if (!g_setup_queue.empty() && setup_turn(now)) {
        auto it = std::find(g_setup_queue.begin(), g_setup_queue.end(), racer);
        if (it != g_setup_queue.end()) {
            g_setup_queue.erase(it);
            g_setup_last = now;
            guest_invoke(c, kUpdateCarSetup, {racer});
            c->r[0] = racer;
        }
    }
    if (defer) st32(racer + kRacerClass, cur);
    fn_0057c484_orig(c);
    if (defer) st32(racer + kRacerClass, stored);
}

// HUD::HUDInstance::Update(float)  vaddr 0x4fce84 sets the player's view rectangle in UI canvas units (0..1 = the
// 1024x768 SumoTool canvas): +0xe4/+0xe0 = x/y of HUD object 0x24f, +0xec/+0xe8 = x/y of HUD object 0x250 (viewport
// corner markers placed by the HUD layout). Name tags map the projected racer position (-1..1 across the camera
// view) into it (HUDObject_NameTag::GetScreenSpacePositions). Wider than 16:9 the HUD runs the 16:9 layout
// (hud_setup_aspect_anchors), whose corner markers do not reach the screen edges, so tags were squeezed toward the
// centre (device: rect x -0.086..1.061, y 0.085..0.885 vs screen -0.270..1.270, 0.028..0.972 at 2868x1320); with no
// layout at all (original quality) they collapse to the top left. With HostConfig::ui_fit, on screens wider than
// 16:9, the rectangle is set to the whole screen in canvas units, from SceneManager::m_SumoToolChopSides.
std::atomic<uint64_t> g_race_hud_frame{0};

void hud_instance_update(CPUState* c) {
    uint32_t self = c->r[0];
    g_race_hud_frame = gl_frame_count();
    fn_0050ce84_orig(c);
    float sw = f32_of(ld32(kScreenW)), sh = f32_of(ld32(kScreenH));
    if (sh <= 0 || sw / sh <= 16.0f / 9.0f + 1e-3f) return;
    float cx = f32_of(ld32(kChopSides)), cy = f32_of(ld32(kChopSides + 4));
    float cw = f32_of(ld32(kChopSides + 8)), ch = f32_of(ld32(kChopSides + 12));
    if (cw <= 0 || ch <= 0) return;
    float left = -cx / cw, top = -cy / ch, right = (1000.0f - cx) / cw, bottom = (1000.0f - cy) / ch;
    static bool logged = false;
    if (!logged) {
        logged = true;
        char buf[200];
        std::snprintf(buf, sizeof buf, "[ui] name-tag view rect x %.3f..%.3f y %.3f..%.3f -> screen x %.3f..%.3f y %.3f..%.3f\n",
                      f32_of(ld32(self + 0xe4)), f32_of(ld32(self + 0xec)), f32_of(ld32(self + 0xe0)), f32_of(ld32(self + 0xe8)),
                      left, right, top, bottom);
        host_log(buf);
    }
    st32(self + 0xe4, bits_f32(left));
    st32(self + 0xe0, bits_f32(top));
    st32(self + 0xec, bits_f32(right));
    st32(self + 0xe8, bits_f32(bottom));
}

// HUD::HUDObject_NameTag::UpdateMainObject(const NameTagParams& p, CurrentKeyFrameState* kf)  vaddr 0x532024 places a
// racer's name tag at p+4/+8 (copied to kf+0xc/+0x10). Those are (projected position + 1) / 2, i.e. the camera view
// mapped onto the 0..1 UI canvas, but the canvas covers only part of a wide screen (65% of 2868x1320), so tags sat at
// ~0.63 of their kart's distance from the centre (device screenshots, log: p.x 0.04..0.69 with the corrected view
// rectangle). With HostConfig::ui_fit, on screens wider than 16:9, the position is mapped onto the screen instead
// (0.5 + (p - 0.5) * screen extent in canvas units, the canvas being centred), for this call only; the parameters
// are restored afterwards so the game's smoothing state is unchanged.
void name_tag_update(CPUState* c) {
    uint32_t p = c->r[1];
    float sw = f32_of(ld32(kScreenW)), sh = f32_of(ld32(kScreenH));
    float cw = f32_of(ld32(kChopSides + 8)), ch = f32_of(ld32(kChopSides + 12));
    if (!p || sh <= 0 || sw / sh <= 16.0f / 9.0f + 1e-3f || cw <= 0 || ch <= 0) {
        fn_00542024_orig(c);
        return;
    }
    uint32_t px = ld32(p + 4), py = ld32(p + 8);
    st32(p + 4, bits_f32(0.5f + (f32_of(px) - 0.5f) * (1000.0f / cw)));
    st32(p + 8, bits_f32(0.5f + (f32_of(py) - 0.5f) * (1000.0f / ch)));
    fn_00542024_orig(c);
    st32(p + 4, px);
    st32(p + 8, py);
}

// ciOSFruitMachine::Update()  vaddr 0x49d078, the loading screen before a race (slot-machine minigame). The race
// starts only when ciOSFruitMachine::ms_GameState == 2 (race data loaded), no reel is spinning, AND the screen's
// elapsed time (this+0x74) has reached a minimum display time, then after 8 more updates (TickFinalise). The minimum
// is a float in .data (no symbol; read by ciOSFruitMachine::UpdateTime and Update as [0x99384c + 0x98]) = 20 s, so
// every race load took at least 20 s however fast the data loaded. HostConfig::fruit_machine_min replaces it (must
// be > 0: UpdateTime divides elapsed by it for the time bar). Logs once per load how long the real loading took.
// SlFileHandle::WaitForJobs()  vaddr 0x3470c8 waits for a file handle's queued job (every SlFileHandle Open, Read,
// Seek, Close goes through it) by polling: lock, look for a pending job, unlock, usleep(16000), repeat. Each operation
// not finished at the first check therefore costs at least 16 ms; device profile: ~1400 such sleeps per race load,
// 27 s of loading at ~1% of a thread in actual reads. With HostConfig::fruit_machine_min (fast race loading) the
// poll interval of this call site only is 500 us. Same loop, same locking.
// Return address of the usleep call in SlFileHandle::WaitForJobs (bl at 0x35713c):
constexpr uint32_t kWaitForJobsSleepReturn = 0x00357140;
uint32_t usleep_filter(uint32_t lr, uint32_t us) {
    return lr == kWaitForJobsSleepReturn && us > 500 ? 500 : us;
}

// minimum display time, float seconds, at 0x99384c + 0x98 in .data (no symbol):
constexpr uint32_t kFruitMachineMinTime = 0x009938e4;
constexpr uint32_t kFruitMachineState = 0x00A55ED8;  // ciOSFruitMachine::ms_GameState
// TrackManager::CreateTrack(TrackInfo*, SlStringT&) (ELF 0x6187b8): r1 = TrackInfo, +0xc = the track's folder name (the game builds
// "levels\\<name>\\" from it). Tells the shadows which track is loading.
void note_loading_track(const char* folder);  // the loading screen's track (fruit_screen_dress)
void note_mobile_vegetation_track(const char* folder);  // (no_sector_visibility: tracks with mobile's vegetation bake)
void create_track(CPUState* c) {
    uint32_t name = c->r[1] ? ld32(c->r[1] + 0xc) : 0;
    char buf[64] = {0};
    for (int i = 0; name && i < 63; ++i) {
        buf[i] = (char)g_guest_mem[name + i];
        if (!buf[i]) break;
    }
    shadows::set_track(buf);
    ssao::set_track(buf);
    note_mobile_vegetation_track(buf);
    gl_tonemap_set_track(buf);
    note_loading_track(buf);
    g_physics_recheck = true;
    fn_006287b8_orig(c);
}

// The loading screen without its slot machine (owner, 2026-11-09): the three reels, their prize panels and the jackpot
// banner (group 0x3abc5561) and the ring / star counter (group 0x17cb15a9) are hidden every frame (HideObject hides one
// object, not a group: every part of them, from iOSFruitMachine's OBJS tree), taps on them do nothing
// (fruit_touch_released). Behind: the track's blurred PC loading picture (image SAARTPLUS_LOADBG_<folder>, added to the
// scene by tools/saartplus_build.py loading_background_pages) on the background object 0x2c744033 (mobile's clouds);
// title 0xd40a19eb ('PLAY TO WIN'): the track's name. (2026-11-09 v3: the picture is no longer a scene image -
// SceneManager::SetNewTexture to pictures packed in the scene, half size - but the PC's own 1024 x 512 DXT1 bound over
// the scene's placeholder by gles_host, gl_loading_picture.) The track is the race setup's (global 0xa53830 -> +0xc TrackInfo
// -> +0xc folder name, what RaceHandler::CreateTrack hands TrackManager::CreateTrack), set before this screen opens.
constexpr uint32_t kFruitHidden[] = {
    0x28ec8834, 0x9e718a35, 0xc2a77b45, 0x0f55df36, 0x17a0b44c, 0x227b594f, 0x33c0200c, 0x31e9b881, 0xa9c81816,
    0x4d80b6ea, 0x6076c2f0, 0xcf43fee4, 0x5a0d5bbc, 0x2f9d8089, 0x7b69b5e8, 0x5e57f795, 0x49baceec, 0x80e64330,
    0x3ee5f99d, 0x39996a4e, 0x361fc9ee, 0xddfd1c7b, 0x9d568a61, 0x213cf19a, 0x4d59085a, 0xcfa5fbc2, 0x05cb8a96,
    0x39335f5e, 0x8a753492, 0xf6a7c352, 0x79b94092, 0xc16d1466, 0x28a98b68, 0x0e2965e5, 0xde61edab, 0xd99f70e9,
    0x2d2ea6c2, 0xeef8ecd4, 0xd75e4d83, 0xb867565d, 0x4c5419a8, 0x228259b8, 0xe200c438, 0x2292a8ce, 0x84e709b6,
    0xa7232dc2, 0xd3dcf07a, 0xba31c6d0, 0xa91b6e15, 0xdd2b4668, 0xdb447be7, 0x799cdb04, 0x01d17277, 0x205fb744,
    0xf9f418f2, 0xf2d99c6c, 0x09c7df48, 0x6f074dfd, 0xc34b68cb, 0x1d5bca47, 0xa65570a5, 0x46645f09, 0xdca265b4,
    0xca1f182e, 0x771681b5, 0xb22875b3, 0xd439489a, 0xd7149d85, 0x53f71ca7, 0x252af5ae, 0x4c8fc8ac, 0x755af042,
    0x43fa6553, 0xa0d239ba, 0x4ca216f2, 0x1046e095, 0x53cdff0f, 0x55b6c9ff, 0x3e149e99, 0xfdd85ff3, 0x1db04d6f,
    0x0558c7a3, 0xbb73d96c, 0x1171d2c3, 0x9b3e66fd, 0x798d11cb, 0xb57a9006, 0x5bcd0806, 0x9acd220e, 0x98c91412,
    0x0adfdb90, 0x6e27d921, 0x8c66fa0c, 0x9037df26, 0x69157e6d, 0xfef79af2, 0x6a2966d6, 0xf487fce8, 0xe2658d5a,
    0x747c7241, 0xc440e74a, 0x3d656555, 0x2175afcc, 0x4bfa8ebc, 0x8c6cca04, 0x9e007794, 0x2835887a, 0x06758160,
    0x5b073c34};
constexpr uint32_t kFruitTitle = 0xd40a19eb, kFruitTitleBar = 0x9228b577;
constexpr uint32_t kRaceSetup = 0x00a53830;
constexpr uint32_t kChangeTextKey = 0x0075c054;  // SceneManager::ChangeTextObjectString(obj, text key)
constexpr uint32_t kGetSceneManager = 0x00455d6c;  // cFrontEndScene::GetSTSceneManager
struct LoadingTrack { const char* folder; const char* name; };
// names: the owner's list (2026-11-09), without the game each track comes from (+ Outrun Bay, Quick Race only, its PC
// name); arenas: no name (title hidden)
constexpr LoadingTrack kLoadingTracks[] = {
    {"seasidehill2", "OCEAN VIEW"}, {"classic_d", "SAMBA STUDIOS"}, {"afterburner", "CARRIER ZONE"},
    {"panzerdragoon", "DRAGON CANYON"}, {"monkeyball", "TEMPLE TROUBLE"}, {"starlightcarnival", "GALACTIC PARADE"},
    {"shinobi", "SEASONAL SHRINES"}, {"skiesofarcadia", "ROGUE'S LANDING"}, {"nights", "DREAM VALLEY"},
    {"billyhatcher", "CHILLY CASTLE"}, {"jetsetradio", "GRAFFITI CITY"}, {"skysanctuary", "SANCTUARY FALLS"},
    {"houseofthedead", "GRAVEYARD GIG"}, {"goldenaxe", "ADDER'S LAIR"}, {"burningrangers", "BURNING DEPTHS"},
    {"allstarfinale", "RACE OF AGES"}, {"samba", "SUNSHINE TOUR"}, {"classic_b", "SHIBUYA DOWNTOWN"},
    {"classic_a", "ROULETTE ROAD"}, {"classic_c", "EGG HANGAR"}, {"outrun", "OUTRUN BAY"}, {"arena_afterburner_ld", nullptr},
    {"arena_houseofthedead_ld", nullptr}, {"arena_jetsetradio_ld", nullptr}, {"arena_monkeyball_ld", nullptr},
    {"arena_starlightcarnival_ld", nullptr}};
bool hide_scene_object(CPUState* c, uint32_t hash, const char* what);
constexpr uint32_t kSceneShowObject = 0x0075bbfc;  // SceneManager::ShowObject(hash, b) (as HideObject; `this` unused)
// ciOSFruitMachine::InitScene: the title (its own string is a row of W's) hidden before the screen's first frame
void fruit_init_scene(CPUState* c) {
    fn_0049ce9c_orig(c);
    host_log("[load] loading screen created\n");
    hide_scene_object(c, 0xd40a19eb, "loading screen title (until the track name is set)");
}
// The track whose data starts loading (GameDataLoader::LoadTrack(TrackInfo*), static: r0 = TrackInfo, +0xc folder;
// device log 1109_load2: TrackManager::CreateTrack comes only 6.2 s in, at the end of loading - the picture showed for
// a split second), else as the race builds it (create_track), with the time it was reported: a report more than 10 s
// before this screen opened belongs to an earlier race.
std::mutex g_loading_mu;
std::string g_loading_folder;
int64_t g_loading_folder_ms = 0;
int64_t loading_now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void note_loading_track(const char* folder) {
    std::lock_guard<std::mutex> lk(g_loading_mu);
    g_loading_folder = folder ? folder : "";
    g_loading_folder_ms = loading_now_ms();
}
std::string setup_track_folder() {
    const uint32_t setup = ld32(kRaceSetup);
    if (!setup || !g_threads_mem || !g_threads_mem->is_mapped(setup + 0xc, 4)) return "";
    const uint32_t info = ld32(setup + 0xc);
    if (!info || !g_threads_mem->is_mapped(info + 0xc, 4)) return "";
    const uint32_t name = ld32(info + 0xc);
    std::string out;
    for (uint32_t k = 0; name && k < 63 && g_threads_mem->is_mapped(name + k, 1); ++k) {
        const char ch = (char)ld8(name + k);
        if (!ch) break;
        out += ch;
    }
    return out;
}
void fruit_screen_dress(CPUState* c, bool new_screen) {
    static std::string applied;
    static bool done = false;
    static int64_t opened = 0;
    if (new_screen) done = false, applied.clear(), opened = loading_now_ms();
    gl_loading_screen_frame();
    for (uint32_t h : kFruitHidden) hide_scene_object(c, h, "loading screen slot machine part");
    std::string folder = setup_track_folder();
    if (folder.empty()) {
        std::lock_guard<std::mutex> lk(g_loading_mu);
        if (g_loading_folder_ms >= opened - 10000) folder = g_loading_folder;
    }
    if (done && folder != applied) done = false;  // another track reported for this screen
    const LoadingTrack* t = nullptr;
    for (const LoadingTrack& x : kLoadingTracks)
        if (strcasecmp(folder.c_str(), x.folder) == 0) t = &x;
    if (!t) {
        hide_scene_object(c, kFruitTitle, "loading screen title (no track yet)");
        if (!done && folder != applied) {
            applied = folder;
            host_log("[load] loading screen: track '" + folder + "' has no picture, mobile's kept\n");
        }
        return;
    }
    const uint32_t sm = guest_invoke(c, kGetSceneManager, {});
    if (!t->name) {  // arena: no name for the title
        hide_scene_object(c, kFruitTitle, "loading screen title (arena)");
        hide_scene_object(c, kFruitTitleBar, "loading screen title bar (arena)");
    } else {  // the name is in the scene's own text table (tools/saartplus_build.py LOADING_NAMES; a runtime string drew
              // one glyph); set every frame, then the title shown (hidden from the screen's creation, fruit_init_scene)
        const std::string key = std::string("SAARTPLUS_TRACKNAME_") + t->folder;
        guest_invoke(c, kChangeTextKey, {sm, kFruitTitle, sumohash(key.c_str())});
        guest_invoke(c, kSceneShowObject, {0, kFruitTitle, 1});
    }
    if (done) return;
    done = true;
    const bool ok_tex = gl_loading_picture(t->folder);  // drawn over the scene's black placeholder (gles_host)
    applied = folder;
    host_log("[load] loading screen: " + folder + (ok_tex ? " -> its picture" : " -> NO picture file") +
             ", title " + (t->name ? t->name : "(hidden)") + ", " + std::to_string(loading_now_ms() - opened) +
             " ms after the screen opened\n");
}
void load_track_data(CPUState* c) {
    const uint32_t info = c->r[0];
    std::string folder;
    if (info && g_threads_mem && g_threads_mem->is_mapped(info + 0xc, 4)) {
        const uint32_t name = ld32(info + 0xc);
        for (uint32_t k = 0; name && k < 63 && g_threads_mem->is_mapped(name + k, 1); ++k) {
            const char ch = (char)ld8(name + k);
            if (!ch) break;
            folder += ch;
        }
    }
    if (!folder.empty()) {
        note_loading_track(folder.c_str());
        gl_loading_picture(folder.c_str());  // at once, not at the screen's first update (owner: a black moment first)
    }
    fn_004efb50_orig(c);
}
// GameConfig::AddTrack(hash, mirrored) (this = r0, track hash = r1): the race's track, chosen when the race is set up -
// ciOSStartGame::WorldTourStart / QuickRaceStart / ... at GO, GameManager::InitTournamentRound per Grand Prix round -
// before the loading screen opens (owner, 2026-11-09: still a brief black screen before the picture; GameDataLoader::
// LoadTrack comes only after the screen is up). The TrackInfo from GameDatabase::GetTrack(hash).
constexpr uint32_t kGetTrackByHash = 0x004e143c;
void config_add_track(CPUState* c) {
    const uint32_t hash = c->r[1];
    fn_004eb58c_orig(c);
    const uint32_t info = guest_invoke(c, kGetTrackByHash, {hash});
    std::string folder;
    if (info && g_threads_mem && g_threads_mem->is_mapped(info + 0xc, 4)) {
        const uint32_t name = ld32(info + 0xc);
        for (uint32_t k = 0; name && k < 63 && g_threads_mem->is_mapped(name + k, 1); ++k) {
            const char ch = (char)ld8(name + k);
            if (!ch) break;
            folder += ch;
        }
    }
    if (!folder.empty()) {
        note_loading_track(folder.c_str());
        gl_loading_picture(folder.c_str());
        host_log("[load] race set up on " + folder + "\n");
    }
}
// ciOSFruitMachine::TouchMenu_AreaReleased: the reels' touch areas (spin, pay) - nothing to tap on this screen now
void fruit_touch_released(CPUState* c) {
    c->r[15] = c->r[14];  // return (replaces the whole function)
}
// ciOSDifficultySelect: the friends' times panel (owner, 2026-11-09: 'remove the button altogether and the image') -
// group 0x83a14cab in iOSMainFE: its picture (Knuckles, Sonic and Tails racing) and the LOG IN TO SEE FRIENDS' TIMES!
// button (two images, its clip and its text)
// + the friends leaderboard's scroll bar (group 0xaadeb24c: 0x2a9b8efc, 0xe946b2dd; owner's capture 7184: a thin bar
// left at the panel's right edge) and its backing image 0x8de84cc7
constexpr uint32_t kDifficultyHidden[] = {0x8cb37f1f, 0x54eaf04e, 0x729c6f05, 0x8f985705, 0x7fc86424,
                                          0x2a9b8efc, 0xe946b2dd, 0x8de84cc7};
void difficulty_hide(CPUState* c) {
    for (uint32_t h : kDifficultyHidden) hide_scene_object(c, h, "difficulty screen friends' times panel part");
}
void difficulty_update(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    fn_004bd26c_orig(c);
    difficulty_hide(c);
    mobile_tour_difficulty(c, self);  // Mobile Tour: no difficulty choice (Expert)
    c->r[15] = lr;
}
void difficulty_pre_update(CPUState* c) {
    fn_004bd480_orig(c);
    difficulty_hide(c);
}

// The bar (load_bar.h) through the game's own ciOSFruitMachine::UpdateTimeBarAnimation(fraction), after UpdateTime set it from the minimum time.
constexpr uint32_t kFruitTimeBar = 0x0049d034;
void loading_bar(CPUState* c, uint32_t self, bool new_screen, bool data_ready) {
    static LoadBar bar;
    static bool open = false, have = false;
    static int64_t t0 = 0;
    static uint64_t b0 = 0;
    static float at[3] = {};
    const std::string path = host_config().run_dir + "/saartplus_load.txt";
    if (!have) have = true, bar.read_file(path);
    if (new_screen || !open) open = true, bar.start(), t0 = loading_now_ms(), b0 = obb_bytes_read(), at[0] = at[1] = at[2] = 0;
    if (bar.track.empty()) bar.track = setup_track_folder();
    if (bar.track.empty()) {  // (the setup names no folder yet: the one reported for this screen, as fruit_screen_dress)
        std::lock_guard<std::mutex> lk(g_loading_mu);
        if (g_loading_folder_ms >= t0 - 10000) bar.track = g_loading_folder;
    }
    const bool was = bar.ready;
    const float t = (loading_now_ms() - t0) / 1000.0f;
    const bool known = bar.known.count(bar.track) != 0;
    const float before = bar.shown, v = bar.update(t, (double)(obb_bytes_read() - b0), data_ready);
    for (int i = 0; i < 3; ++i) if (!at[i] && v >= 0.25f * (i + 1)) at[i] = t;
    guest_invoke(c, kFruitTimeBar, {self, bits_f32(v)});
    if (data_ready && !was) {
        char buf[240];
        std::snprintf(buf, sizeof buf, "[load] bar: %s, %s; 25 / 50 / 75 %% at %.1f / %.1f / %.1f s, %.0f %% when the data was ready at %.1f s, %.1f MB read\n", bar.track.c_str(),
                      known ? "on its last load" : "by time (first load)", at[0], at[1], at[2], before * 100, t, (obb_bytes_read() - b0) / 1048576.0);
        host_log(buf);
        if (bar.learn()) bar.write_file(path);
    }
}

void fruit_machine_update(CPUState* c) {
    const HostConfig& cfg = host_config();
    uint32_t self = c->r[0];
    st32(kFruitMachineMinTime, bits_f32(cfg.fruit_machine_min));
    static bool reported = false;
    static float last_elapsed = 0;
    float elapsed = f32_of(ld32(self + 0x74));
    const bool new_screen = elapsed < last_elapsed || (elapsed == 0.0f && last_elapsed == 0.0f);
    if (elapsed < last_elapsed) reported = false;  // a new loading screen
    last_elapsed = elapsed;
    if (!reported && ld32(kFruitMachineState) == 2) {
        reported = true;
        char buf[160];
        std::snprintf(buf, sizeof buf, "[load] race data ready after %.1f s on the loading screen (minimum %.1f s)\n", elapsed,
                      f32_of(ld32(kFruitMachineMinTime)));
        host_log(buf);
    }
    const bool data_ready = ld32(kFruitMachineState) == 2;  // (3 = over: may be left from the race before)
    fn_004ad078_orig(c);
    loading_bar(c, self, new_screen, data_ready);
    fruit_screen_dress(c, new_screen);
}


// ciOSMenuHelper::RefreshTiles (tile menus such as the character select): assigns each visible tile to a slot
// (SetupTileObj -> SetupTileInfo: this[0x18 + 4 slot] = tile) and hides the remaining slots (up to 9) by keyframe only,
// so a hidden slot keeps its last tile. Its touch area is still live: with 16 racers the list end leaves slot 6
// hidden over the last tile, and one tap there releases two areas mapped to that tile = select, then confirm (device
// log 2026-10-21). Fix: slots not assigned by a refresh are set to -1 (TouchMenu_AreaReleased ignores -1).
uint32_t g_refresh_slots = 0;  // bit per slot assigned during the current refresh
bool g_in_refresh = false;
void menu_setup_tile_obj(CPUState* c) {
    if (g_in_refresh && c->r[1] < 32) g_refresh_slots |= 1u << c->r[1];
    fn_004a04d0_orig(c);
}
void menu_refresh_tiles(CPUState* c) {
    uint32_t self = c->r[0];
    g_refresh_slots = 0;
    g_in_refresh = true;
    fn_004a0504_orig(c);
    g_in_refresh = false;
    uint32_t areas = ld32(self + 0x81c);
    for (uint32_t k = 0; k < 9 && k < areas; ++k)
        if (!(g_refresh_slots & (1u << k))) st32(self + 0x18 + 4 * k, 0xffffffffu);
}

// SlModelSegment_Platform::BeginDraw(ctx, model render context): for a CPU-skinned segment (segment +0x2c = skinning
// table) SetStreams reads the dynamic-buffer info at model render context +0x34 (set by CmdSetDynamicVertexBuffers2
// from the model's work area: InitWorkArea writes {0, 0, 2 buffers, 1 stream, .., ->self + 0x18}). Converted Vita
// content with a broken dynamic buffer crashed there (2026-10-21, Monkey Ball); this guard logs the segment and skips
// its draw (draw state +0x30 = 5: KickDraw returns without drawing) instead.
}  // namespace
extern GuestMemory* g_threads_mem;
namespace {
void segment_begin_draw(CPUState* c) {
    uint32_t seg = c->r[0], mrc = c->r[2];
    if (ld32(seg + 0x2c)) {
        uint32_t dyn = ld32(mrc + 0x34);
        bool ok = dyn && g_threads_mem && g_threads_mem->is_mapped(dyn, 0x20) && ld8(dyn + 8) == 2 && ld32(dyn + 0x10) == dyn + 0x18;
        if (!ok) {
            static int logged = 0;
            if (logged++ < 8) {
                char b[400];
                int n = std::snprintf(b, sizeof b, "[draw] SKIPPED skinned segment %08x: dynamic buffer info %08x not valid; segment", seg, dyn);
                for (int k = 0; k < 15 && n < 380; ++k) n += std::snprintf(b + n, sizeof b - n, " %08x", ld32(seg + 4 * k));
                std::snprintf(b + n, sizeof b - n, "\n");
                host_log(b);
            }
            st32(mrc + 0x30, 5);
            c->r[15] = c->r[14];  // return to the caller (the lifted caller checks pc == its return address)
            return;
        }
    }
    fn_006d471c_orig(c);
}

// SlModel::SetMaterialAnim(model, rc, material, u8* records) (ELF 0x6c1bd0): records {u16 type, u16 size, ...}; type 2
// ends the list, 3 / 4 animate the material, any other type is skipped by its size. A record of size 0 (not type 2)
// loops forever: the Casino Park freeze (hang reports 17:18 / 17:36, 2026-10-25: render thread at the return address
// of this call in CmdRenderSegment, the game thread in SlRenderer::Sync). Guard: the list is walked first (at most
// kMaxAnimRecords records, every record mapped); a list that does not reach type 2 is logged and not applied.
constexpr uint32_t kMaxAnimRecords = 256;
void set_material_anim(CPUState* c) {
    uint32_t p = c->r[3], k = 0;
    bool ok = false;
    for (; k < kMaxAnimRecords && g_threads_mem && g_threads_mem->is_mapped(p, 4); ++k) {
        uint32_t type = ld16(p), size = ld16(p + 2);
        if (type == 2) { ok = true; break; }
        if (size == 0) break;
        p += size;
    }
    if (!ok) {
        static int logged = 0;
        if (logged++ < 12) {
            // identify the model for the build tools: its command block (resource block +0x1c, the base the game adds
            // the command's offset to), the list's offset in it, the first record headers, the block's first words
            uint32_t res = ld32(c->r[0] + 0xc), base = res ? ld32(res + 0x1c) : 0;
            char b[640];
            int n = std::snprintf(b, sizeof b, "[draw] material animation of model %08x not applied: list at %08x has no end "
                                  "(record %u at %08x); cmd block %08x, list offset %#x; records:", c->r[0], c->r[3], k, p,
                                  base, c->r[3] - base);
            uint32_t q = c->r[3];
            for (int i = 0; i < 6 && n < 560 && g_threads_mem && g_threads_mem->is_mapped(q, 4); ++i) {
                n += std::snprintf(b + n, sizeof b - n, " %u/%u", ld16(q), ld16(q + 2));
                if (!ld16(q + 2)) break;
                q += ld16(q + 2);
            }
            n += std::snprintf(b + n, sizeof b - n, "; block head");
            for (int i = 0; i < 8 && base && n < 620; ++i) n += std::snprintf(b + n, sizeof b - n, " %08x", ld32(base + 4 * i));
            std::snprintf(b + n, sizeof b - n, "\n");
            host_log(b);
        }
        c->r[15] = c->r[14];
        return;
    }
    if (!ld32(c->r[0] + 0x48)) {  // no attribute values (a model without a skeleton): the game reads through the null pointer - Graffiti City's crash, 2026-12-23
        static int said = 0;
        if (said++ < 12) {
            char b[120];
            std::snprintf(b, sizeof b, "[draw] material animation of model %08x not applied: no attribute values\n", ld32(c->r[0]));
            host_log(b);
        }
        c->r[15] = c->r[14];
        return;
    }
    fn_006d1bd0_orig(c);
}

std::atomic<bool> g_pc_vegetation{false};
std::atomic<float> g_foliage_low{0.0f};  // (foliage_low: the track's figure for FOLIAGE LOW)
std::atomic<bool> g_pc_env_small_cull{false};  // (setup_instances_pvs: the PC environment bake's pieces at pixel cull 1)
std::atomic<bool> g_dc_track{false};  // (setup_instances_pvs: Dragon Canyon - its placed environment pieces drawn out of view now and then)
std::atomic<bool> g_pc_veg_small_cull{false};  // (setup_instances_pvs: the PC bake's small pieces under Ocean View's pixel cull)
// (+ Shibuya, PC environment - owner, 2026-12-17: invisible grated floor, subway walls and ceilings; log owner_1217e: '[pvs] PC environment,
// last 3000 tests: 3174 instances left out by the area tables, 2293 drawn' - the Vita's sector masks read against the PC's pieces; the
// PC's own table (PC_PVS_TRACKS) broke the camera's area lookup, every racer a boat)
const char* const kNoPvsTracks[] = {"classic_c"};  // (Egg Hangar / Death Egg 2026-12-24: the PC has no table there at all, the Vita's is made for the Vita's pieces)  // (Samba Studios out 2026-12-17: the PC environment, its PC table - PC_PVS_TRACKS samba)  // (classic_b out again 2026-12-17: the PC's own table, PC_PVS_TRACKS - the frame drops over the city)
// Shibuya's PC-only models added through stand-ins (saartplus_build add_pc_extra_models: copies of the island water's entity, whose sector
// list is not theirs) drawn without the sector lists - the tunnel 0823f0ff, the track construction c19b9068
constexpr uint32_t kSbNoPvsModels[] = {0x0823f0ffu, 0xc19b9068u};
std::atomic<bool> g_sb_pvs{false};
// ... and on them, only these models (owner, 2026-11-25: "why can't we make sure the hangar roof always draws and not the entire
// map?" - the whole track without its sector lists: 300-550 draws a frame against ~50-90, the phone warm in one race; the
// race warm-up instead kept too little, the game also culls by view): Samba Studios' studio shells - hangar walls / roofs /
// shutters - are one baked model, se_entity_afterburn_bakeddefinition_environment (47.7k triangles); the sets inside them
// (kong b66c1a7e, scifi 30fef698) keep their sector lists.
// (+ kong b66c1a7e, 2026-11-25: with the shells alone the first hangar - the gorilla set - still popped on entry, its ceiling in
// the set's own bake; pull 175811: the shells matched 42 tests a frame, heat nominal all race)
// (+ scifi 30fef698 the same day: the moon surface "a white that's a little too bright instead of the dark blue" - lit by the sun
// with its set's ceiling not drawn)
// (+ Shibuya's PC track 29fbced3 and terrain 74f2f772, 2026-12-17: PC pieces under the Vita's model hashes, as the environment bake)
// (+ Shibuya's PC-only subway tunnel 0823f0ff / track construction c19b9068 - saartplus_build add_pc_extra_models' stand-ins, 2026-12-17:
// copies of the island water's entity, whose sector list is not theirs)
constexpr uint32_t kNoPvsModels[] = {0xb25adf2cu, 0xb66c1a7eu, 0x30fef698u, 0x29fbced3u, 0x74f2f772u, 0x0823f0ffu, 0xc19b9068u};
// ... and on every track the boost pads, rings and chevron gates (owner, 2026-12-01: "boost rings seem to obviously pop in too
// on some maps"; Burning Rangers captures 10495 / 10517: the purple chevron gate at -160 30 80 not drawn at all from the tunnel
// ~130 units away, drawn on entering the room ~105 away - its LOD table never culls by distance, so the camera's sector did not
// list it): se_entity_boostpadland / x3 / water / air, boost_slipstream, chevronb, chevrons_scale / 2 / 3,
// root_chevron_anim_lod2 (the same hashes on every Vita track). Distance and view culling stay.
constexpr uint32_t kNoPvsBoostModels[] = {0x2d52cff4u, 0x7bfcc073u, 0xb238020cu, 0x6ee7d01eu, 0x276d6ae3u, 0xd977c10cu,
                                          0xe4757475u, 0xeda4f172u, 0xa80bc790u, 0x1beaa699u};
std::atomic<uint64_t> g_boost_pvs_hits{0};
std::atomic<uint64_t> g_no_pvs_hits{0}, g_pvs_tests{0}, g_pvs_stale{0};
std::atomic<bool> g_no_pvs_track{false};
std::atomic<bool> g_veg_drawing{false};
std::mutex g_veg_arr_mu;
std::unordered_set<uint32_t> g_veg_arrays;  // this frame's vegetation instance arrays (setup_instances_pvs)
uint64_t g_veg_arrays_frame = 0;
void veg_array_note(uint32_t arr) {
    std::lock_guard<std::mutex> lk(g_veg_arr_mu);
    const uint64_t f = gl_frame_count();
    if (f != g_veg_arrays_frame) g_veg_arrays.clear(), g_veg_arrays_frame = f;
    g_veg_arrays.insert(arr);
}
bool veg_array_is(uint32_t arr) {
    std::lock_guard<std::mutex> lk(g_veg_arr_mu);
    return g_veg_arrays_frame == gl_frame_count() && g_veg_arrays.count(arr);
}

// SlModelSegment_Platform::Render(segment, rc, SlModelRenderContext& m) (ELF 0x6c4e70): for i < m[0] instances
// (m[4], 0x120 bytes each) RenderSectors walks the u16 sector list m[0x28] (0 = the built-in one) up to 0xffff.
// Owner's Casino Park freeze (hang report 2026-10-25 17:18, frame 12438): the render thread never left
// SlModel::CmdRenderSegment -> this (inlined into the lifted caller), the game thread waiting in SlRenderer::Sync.
// Guard: an instance count over kMaxInstances, an unmapped instance array, or a sector list without 0xffff within
// kMaxSectors entries is logged (segment words, count, list) and the segment is not drawn.
constexpr uint32_t kMaxInstances = 4096, kMaxSectors = 8192;
void segment_render(CPUState* c) {
    uint32_t seg = c->r[0], m = c->r[2];
    uint32_t n = ld32(m), arr = ld32(m + 4), list = ld32(m + 0x28);
    const char* why = nullptr;
    if (n > kMaxInstances) why = "instance count";
    // (first and last byte: is_mapped wants the range inside one region, and an array of the frame's temp buffer can span two
    // adjacent ones - owner, 2026-11-22: Ocean View's PC palms vanished on one frame per temp-buffer cycle, 244 / 298-instance
    // segments at the same address skipped here: every other frame with the game's 2 buffers, one in 4 with 4)
    else if (n && (!g_threads_mem || !g_threads_mem->is_mapped(arr, 1) || !g_threads_mem->is_mapped(arr + 0x120 * n - 1, 1)))
        why = "instance array";
    else if (list) {
        uint32_t k = 0;
        if (!g_threads_mem || !g_threads_mem->is_mapped(list, 2)) why = "sector list pointer";
        else {
            while (k < kMaxSectors && g_threads_mem->is_mapped(list + 2 * k, 2) && ld16(list + 2 * k) != 0xffff) ++k;
            if (k == kMaxSectors || !g_threads_mem->is_mapped(list + 2 * k, 2)) why = "sector list end";
        }
    }
    if (why) {
        static int logged = 0;
        if (logged++ < 12) {
            char b[400];
            int k = std::snprintf(b, sizeof b, "[draw] SKIPPED segment %08x (%s): instances %u at %08x, sectors %08x; segment",
                                  seg, why, n, arr, list);
            for (int i = 0; i < 12 && k < 380; ++i) k += std::snprintf(b + k, sizeof b - k, " %08x", ld32(seg + 4 * i));
            std::snprintf(b + k, sizeof b - k, "\n");
            host_log(b);
        }
        st32(m + 0x30, 0);
        st32(m + 0x28, 0);
        c->r[15] = c->r[14];
        return;
    }
    const bool vd = g_pc_vegetation.load() && n && veg_array_is(arr);
    if (vd) g_veg_drawing = true;
    fn_006d4e70_orig(c);
    if (vd) g_veg_drawing = false;
}

// SlModel::CmdSelectLod(SlRenderContext&, SlRenderCommandWork& w)  vaddr 0x6d0204 (ELF 0x6c0204, disassembled 2026-10-21):
//   cmd = w[0xd0]: u16 +2 size, u16 +4 per-instance byte offset, u16 +6 entry count, entries at +0xc (12 bytes:
//   {min, max, value}); per instance (w[0xe4] of 0x120 bytes at w[0xe8], skipped when u16 +0x88 == 1 or the byte
//   at +0x84 + offset is already set): metric = bound radius * w[0xc0] / view depth; the first entry with
//   min <= metric < max gives the byte, none gives 0xff (not drawn).
// SAART+: whenever an entry is chosen, the highest-detail one (largest max) is used instead: the owner's racers are
// the HD mod's, whose low-detail versions are the stock mobile ones (Tails's is incomplete: crash on Monkey Ball,
// where the racers drew their low LODs). Distance culling (no entry) is kept. The scale w[0xc0] is logged.
// BoostStart::OnExit clears the racer's start boost level (+0xb40c, read by GameEffectBoost::Vehicle::Update: the blue-purple swirl at
// the wheels) only past an early return (no global flag, this + 0x34 = 0): the swirl then stayed for the whole race (owner, 2026-11-03,
// captures 61314, 94993, 2664: no boost requested, level 0). Cleared here on every exit, as that path does.
// BehaviourHuman::UpdateControls: the player's kart is under touch control (not the countdown grid, not the AI that
// drives it after the finish, not loading or results screens). The button opacity applies only then.
// Vehicle stop checker (owner, 2026-11-14: Samba Studios' first moon-area ramp still stops the car dead; log 1114_cameo:
// '[stop] camera 62 -> 1 units/s in 0.58 s' at 304.9 -33.1 310.4 -> 303.6 -36.8 342.0, right after 'TRANSFORM BOOST!' -
// the car -> boat change at the orange liquid). Every frame the player's Racer (this + 0x28, as UpdateControls reads it):
// speed (GetVehicleSpeedMps), transform state / vehicle type, surface type / flags, slowdown, time in the air. Changes of
// transform or vehicle type are logged ('[vehicle] ...', 60 max); a fall from over 12 to under 3 m/s within 0.6 s dumps
// the last 1.2 s of samples ('[vehicle stop] ...', 12 stops max). Guest addresses = csv + 0x10000.
constexpr uint32_t kRacerSpeedMps = 0x005728f0, kRacerTransformState = 0x0057507c, kRacerTransformType = 0x005750a0,
                   kRacerSurfaceType = 0x00572294, kRacerSurfaceFlags = 0x00572308, kRacerSlowdown = 0x00574e9c,
                   kRacerTimeInAir = 0x00575a78;
struct VehSample { double t; uint64_t frame; float speed, slow, air; uint32_t ts, vt, surf, flags; };
// Jump checker (owner, 2026-11-26: "going off some ramps will throw you too high or at an awkward angle" - Beat, Gum, Ryo,
// sometimes Sonic): each jump of the player's kart from takeoff (time in the air leaves 0) to landing: speed, the body's
// velocity at takeoff (x, y up, z), how high it rose above the takeoff point, the time in the air, the steepest nose
// angle on the way, and the physics step (smooth physics: 1/60 at FPS 60, the game's 1/30 at FPS 30 - the A/B).
// Body by vehicle type as Racer::GetPhysPosition (ELF 0x5610c4): 1 boat [racer+0x27c8], 2 plane [racer+0x4f18],
// else car [racer+0x78]; its matrix rows at +0x90 / +0xa0 / +0xb0, position +0xc0. Velocity: the physics body
// (ELF 0x5614b0, as Racer::GetLinVelocity) +0x180.
constexpr uint32_t kRacerPhysBody = 0x005714b0;
constexpr uint32_t kPickSafeRacingLine = 0x0057948c;  // Racer::PickRandomSafeRacingLineForDriveMode(unsigned, unsigned, SlVector4*, unsigned)
// Racer::RequestLocalRespot(int reason, int, int) (ELF 0x56b418): the respot the game itself uses for a stuck or lost racer -
// RacerHandOfGod (0x58ff28 car, 0x58fd6c boat, 0x5903f8 / 0x590608 its update) and DistanceRespotInstanceNode::RespotRacer
// (0x44a624) call it as (racer, 3..6, 3, -1); here as the distance respot does (6, 3, -1). It does nothing while the racer
// is already respotting (Racer::IsRespotting) or outside the race states.
constexpr uint32_t kRequestLocalRespot = 0x0057b418;
// CPU stuck checker (owner, 2026-11-26, NiGHTS capture 36060: "Shadow the character was stuck", "cpu still seem to get
// really left behind on this course specifically"): Racer::Update (guest 0x594718) for each AI racer (racer + 0xa4a8
// is 7 or 9, Racer::IsAiPlayer), while racing: its body position (as jump_check). Once it has driven 50 units, a stretch
// of 3 s within 15 units of one spot is logged as stuck with where, its form and speed, and logged again when it moves
// on (how long). Every 10 s one line with every AI racer's position and speed. Name: RacerInfo (racer + 0x20) + 0x10.
struct CpuTrack {
    float anchor[3] = {}, start[3] = {};
    float last[3] = {};
    double since = 0, stuck_at = 0;
    bool started = false, stuck = false;
    int respots = 0;
    std::string name;
};
void cpu_stuck_check(CPUState* c, uint32_t racer) {
    static std::map<uint32_t, CpuTrack> cpus;
    static uint32_t last_first = 0;
    static double last_line = 0;
    static int logged = 0;
    if (!host_config().racing_now) { cpus.clear(); return; }
    {   // (a restart: every CPU racer forgotten - owner, 2026-12-10, "when I restart ... all the enemy racers begin flashing like they fell off
        // the map ... and be put in a straight line", every track: 'started' outlived the restart, so the grid's countdown read as stuck and
        // they were respotted after 4 s)
        static uint32_t seen_restarts = 0;
        const uint32_t rs = gl_race_restarts();
        if (rs != seen_restarts) seen_restarts = rs, cpus.clear(), last_first = 0;
    }
    const uint32_t kind = ld32(racer + 0xa4a8);
    if (kind != 7 && kind != 9) return;
    const auto fl = [](uint32_t a) { float x; uint32_t u = ld32(a); std::memcpy(&x, &u, 4); return x; };
    const auto fl_u = [](uint32_t u) { float x; std::memcpy(&x, &u, 4); return x; };
    const uint32_t vt = ld32(racer + 0x9d88);  // drive mode: 0 car, 1 boat, 2 plane (the body as GetPhysPosition)
    const uint32_t body = vt == 1 ? ld32(racer + 0x27c8) : vt == 2 ? ld32(racer + 0x4f18) : ld32(racer + 0x78);
    if (!body) return;
    const float p[3] = {fl(body + 0xc0), fl(body + 0xc4), fl(body + 0xc8)};
    // (played time: a pause, or the app in the background, is not time spent in one place)
    static double now = 1.0, wall = 0.0;
    {
        const double w = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        now += std::clamp(w - wall, 0.0, 0.1), wall = w;
    }
    std::string name = "?";
    if (const uint32_t info = ld32(racer + 0x20)) {
        name.clear();
        for (uint32_t a = ld32(info + 0x10); a && name.size() < 24; ++a) {
            const char ch = (char)ld8(a);
            if (!ch) break;
            name += ch;
        }
    }
    CpuTrack& t = cpus[racer];
    t.name = name;
    const auto dist = [](const float* a, const float* b) { return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2])); };
    // (put somewhere else - over 20 units in one update - without a respot from here: the grid of a restarted race. Its 50 units counted from the
    // old place: every racer read as driving, then as stuck through the countdown, and was respotted - owner, 2026-12-27: "racers blinking and
    // being put into a straight line after a race restart"; log 011406: all seven at 4 s, and again 4 s later)
    if (t.since != 0 && t.respots == 0 && dist(p, t.last) > 20.0f) t = CpuTrack{}, t.name = name;
    std::memcpy(t.last, p, sizeof p);
    if (t.since == 0) { std::memcpy(t.anchor, p, sizeof p), std::memcpy(t.start, p, sizeof p), t.since = now; }
    if (!t.started && dist(p, t.start) > 50.0f) t.started = true, std::memcpy(t.anchor, p, sizeof p), t.since = now;
    char b[240];
    if (dist(p, t.anchor) > 15.0f) {
        if (t.stuck && logged < 120) {
            ++logged;
            std::snprintf(b, sizeof b, "[cpu stuck] %s moving again after %.1f s (at %.0f %.0f %.0f)\n", name.c_str(), now - t.stuck_at, p[0], p[1], p[2]);
            host_log(b);
        }
        t.stuck = false, t.respots = 0, std::memcpy(t.anchor, p, sizeof p), t.since = now;
    } else if (t.started && t.stuck && t.respots < 5 && now - t.since > 4.0) {
        // put back on the course, as the game does for a stuck CPU car (BehaviourAICarTrack::UpdateStuck, ELF 0x41c4e4:
        // under 15 m/s and off the racing line for 2 s -> Racer::PickRandomSafeRacingLineForDriveMode(racer, 1, 1, 0,
        // flag)); planes have no such check (owner, 2026-11-26: Shadow, then Beat, stuck under NiGHTS' floating pillars
        // at -378 -63 -248 for the rest of the race)
        const float sp = fl_u(guest_invoke(c, kRacerSpeedMps, {racer}));
        if (sp < 15.0f) {
            const uint32_t st = ld32(racer + 0xa240);
            const uint32_t flag = st ? (ld32(st + 0xc) >> 7) & 1 : 0;
            // (owner, 2026-11-27: "i saw a stuck racer" - the racing-line pick alone left NiGHTS stuck 28 s at -211 -89 -498 as a
            // plane: it chooses a line, it does not move the racer) - the game's respot, as its distance triggers do; tried
            // again every 4 s while the racer stays put (t.since restarts)
            guest_invoke(c, kPickSafeRacingLine, {racer, 1, 1, 0, flag});
            guest_invoke(c, kRequestLocalRespot, {racer, 6, 3, 0xffffffffu});
            ++t.respots;
            t.since = now;
            if (logged < 120) {
                ++logged;
                std::snprintf(b, sizeof b, "[cpu stuck] %s respotted (try %d, stuck at %.0f %.0f %.0f, drive mode %u, speed %.1f m/s)\n",
                              name.c_str(), t.respots, p[0], p[1], p[2], vt, sp);
                host_log(b);
            }
        }
    } else if (t.started && !t.stuck && now - t.since > 3.0) {
        t.stuck = true, t.stuck_at = t.since;
        if (logged < 120) {
            ++logged;
            const float sp = fl_u(guest_invoke(c, kRacerSpeedMps, {racer}));
            std::snprintf(b, sizeof b, "[cpu stuck] %s within 15 units for 3 s at %.0f %.0f %.0f, drive mode %u, speed %.1f m/s, frame %llu\n",
                          name.c_str(), p[0], p[1], p[2], vt, sp, (unsigned long long)gl_frame_count());
            host_log(b);
        }
    }
    if (last_first == 0 || racer == last_first) {  // once a round of racers: the 10 s line
        last_first = racer;
        if (now - last_line > 10.0) {
            last_line = now;
            std::string line = "[cpu] positions:";
            for (auto& kv : cpus) {
                char e[64];
                const float sp = fl_u(guest_invoke(c, kRacerSpeedMps, {kv.first}));
                std::snprintf(e, sizeof e, " %s %.0f m/s%s;", kv.second.name.c_str(), sp, kv.second.stuck ? " STUCK" : "");
                line += e;
            }
            host_log(line + "\n");
        }
    }
}
// Flight stick checker (owner, 2026-11-28: plane turning "all or nothing" at 30 fps, "smooth and gradual" at 60):
// Racer::HandleInputFlightStick(x, y) (guest 0x5843d0) - the stick the plane is given each call; every 2 s in flight, how
// the x / y values spread (0, under 0.25, under 0.75, 0.75+), their mean size, and how often x flipped sign.
// BehaviourHuman::UpdateControls running (human_update_controls): the stick comes from the player. Outside it (Sky Sanctuary's
// rolling start, owner 2026-11-28: "the rolling start had me going in the completely wrong direction" - the game flies the
// player's plane itself, [stick] y 1.00 for 2 s before GO with nobody on the stick) it is the game's own steering: left as is.
bool g_in_human_controls = false;
std::atomic<uint64_t> g_player_fly_frame{0};  // the last frame the player flew (human controls, plane form): gl_player_flying
void flight_stick(CPUState* c) {
    const auto f = [](uint32_t u) { float x; std::memcpy(&x, &u, 4); return x; };
    float x = f(c->r[1]), y = f(c->r[2]);
    const uint32_t racer = c->r[0];
    const uint32_t kind = ld32(racer + 0xa4a8);  // (the player only: every plane comes through here - 9 calls a frame)
    // The player's turn stick below 60 fps (owner, 2026-11-28: "handling feels excessive at 30 fps its really hard to control";
    // recordings 17-53-50 / 17-54-50, the same instant left turn on NiGHTS: the view turned 81 px in its fastest second at 60,
    // 145 at 30 - 1.8x; '[physics]': one step a frame, 1/30 s at 30). The plane's turn grows with the step length, so the stick
    // x is scaled to the 60 fps turn: 0.56 at 30 (81 / 145), in between by the step length (40: 0.78, 45: 0.85, 50: 0.91),
    // 1 at 60 and above. Only the player's stick (CPU planes steer by their own feedback). (+ y, the same scale - owner, same
    // day: "Up and down still feel the same": pitch follows the same step length)
    // (Inverted pitch with a controller - owner, 2026-11-28 - is done on the pad's own stick in ios_input.mm while
    // gl_player_flying: done here it also flipped the game's own flying in the rolling start.)
    if (kind != 7 && kind != 9 && g_in_human_controls) g_player_fly_frame = gl_frame_count();
    const long rf_now = std::lround(host_config().race_fps);
    // (off since 2026-12-01: the turn is restored at faster physics instead - plane_turn_scaled; 30 fps flies as the original)
    const float x_scale = 1.0f;
    if (kind != 7 && kind != 9 && g_in_human_controls && x_scale < 1.0f) {
        x *= x_scale, y *= x_scale;
        std::memcpy(&c->r[1], &x, 4);
        std::memcpy(&c->r[2], &y, 4);
        static long told = 0;
        if (told != rf_now) {
            told = rf_now;
            char m[120];
            std::snprintf(m, sizeof m, "[plane] FPS %ld: player flight stick x and y scaled by %.2f (the 60 fps turn)\n", rf_now, x_scale);
            host_log(m);
        }
    }
    fn_005843d0_orig(c);
    if (kind == 7 || kind == 9) return;
    // the plane's response (owner, 2026-11-28: "the handling feels excessive at 30 fps its really hard to control" - the stick
    // it gets is as graded at 30 as at 60): its body's heading change per second against the stick (a least-squares slope),
    // its bank, and a check that +0xb0 is the nose (its direction against the velocity)
    // per vehicle form (drive mode +0x9d88: 0 car, 1 PLANE, 2 boat - 2026-11-28 NiGHTS flying race: 32 of 33 windows in mode 1,
    // bank to 88 deg; the 11-14 note had it right; the earlier '1 boat' labels below were wrong, the bodies read are kept)
    // (was: 0 car, 1 boat, 2 plane - the body as GetPhysPosition: car +0x78, boat +0x27c8,
    // plane +0x4f18), each from its own body. (Transform type 1, tried last, is the BOAT: this checker read the plane's idle
    // body in the boat - heading 0, bank 0, drive mode 1 throughout; 2026-11-28)
    static double r_last_t[3] = {}, r_sxy[3] = {}, r_sxx[3] = {}, r_roll[3] = {}, r_rollmax[3] = {}, r_align[3] = {};
    static float r_last_yaw[3] = {};
    static int r_n[3] = {};
    {
        const uint32_t dm = ld32(racer + 0x9d88);
        const uint32_t body = dm == 2 ? ld32(racer + 0x4f18) : dm == 1 ? ld32(racer + 0x27c8) : dm == 0 ? ld32(racer + 0x78) : 0;
        const double tn = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (body) {
            const auto fl = [](uint32_t a) { float v; uint32_t u = ld32(a); std::memcpy(&v, &u, 4); return v; };
            const float fx = fl(body + 0xb0), fy = fl(body + 0xb4), fz = fl(body + 0xb8);
            const float yaw = std::atan2(fx, fz) * 57.29578f;
            const float roll = std::asin(std::max(-1.0f, std::min(1.0f, fl(body + 0x94)))) * 57.29578f;
            const double dt = tn - r_last_t[dm];
            if (r_last_t[dm] > 0 && dt > 0.004 && dt < 0.2) {
                float d = yaw - r_last_yaw[dm];
                while (d > 180.0f) d -= 360.0f;
                while (d < -180.0f) d += 360.0f;
                const double rate = d / dt;
                r_sxy[dm] += x * rate, r_sxx[dm] += (double)x * x, r_roll[dm] += std::fabs(roll), ++r_n[dm];
                r_rollmax[dm] = std::max(r_rollmax[dm], (double)std::fabs(roll));
                const uint32_t pb = guest_invoke(c, kRacerPhysBody, {racer});
                if (pb) {
                    const float vx = fl(pb + 0x180), vy = fl(pb + 0x184), vz = fl(pb + 0x188);
                    const float vl = std::sqrt(vx * vx + vy * vy + vz * vz), fln = std::sqrt(fx * fx + fy * fy + fz * fz);
                    if (vl > 1.0f && fln > 1e-3f) r_align[dm] += (fx * vx + fy * vy + fz * vz) / (vl * fln);
                }
            }
            if (dt > 0.004 || r_last_t[dm] == 0) r_last_t[dm] = tn, r_last_yaw[dm] = yaw;
        }
    }
    static double t0 = 0;
    static int n = 0, bx[4] = {}, by[4] = {}, flips = 0, logged = 0;
    static double sx = 0, sy = 0;
    static float last_x = 0;
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (t0 == 0) t0 = now;
    const auto bin = [](float v) { v = std::fabs(v); return v < 0.01f ? 0 : v < 0.25f ? 1 : v < 0.75f ? 2 : 3; };
    ++n, ++bx[bin(x)], ++by[bin(y)], sx += std::fabs(x), sy += std::fabs(y);
    if ((x > 0.01f && last_x < -0.01f) || (x < -0.01f && last_x > 0.01f)) ++flips;
    last_x = x;
    if (now - t0 >= 2.0) {
        if (logged < 300 && (bx[1] + bx[2] + bx[3] + by[1] + by[2] + by[3]) > 0) {
            ++logged;
            char b[260];
            std::snprintf(b, sizeof b, "[stick] %d calls in %.1f s (FPS %ld): x 0 %d, <.25 %d, <.75 %d, .75+ %d (mean |x| %.2f, sign flips %d); y 0 %d, <.25 %d, <.75 %d, .75+ %d (mean |y| %.2f)\n",
                          n, now - t0, std::lround(host_config().race_fps), bx[0], bx[1], bx[2], bx[3], sx / n, flips, by[0], by[1], by[2], by[3], sy / n);
            host_log(b);
            static const char* const kForm[3] = {"car", "plane", "boat"};
            for (int k = 0; k < 3; ++k)
                if (r_n[k] > 10) {
                    std::snprintf(b, sizeof b, "[plane] FPS %ld %s: heading %.0f deg/s per unit stick x (%d samples), bank mean %.0f max %.0f deg, nose vs velocity %.2f\n",
                                  std::lround(host_config().race_fps), kForm[k], r_sxx[k] > 1e-6 ? r_sxy[k] / r_sxx[k] : 0.0, r_n[k], r_roll[k] / r_n[k],
                                  r_rollmax[k], r_align[k] / r_n[k]);
                    host_log(b);
                }
        }
        t0 = now, n = flips = 0, sx = sy = 0;
        for (int k = 0; k < 3; ++k) r_sxy[k] = r_sxx[k] = r_roll[k] = r_rollmax[k] = r_align[k] = 0, r_n[k] = 0;
        for (int i = 0; i < 4; ++i) bx[i] = by[i] = 0;
    }
}
// SlAeroplaneDrift::InternalCalcDriftForces(float dt) (guest 0x6e54d4): the drift's turn force (+0x7c) = the drift
// direction (+0x50, +-1) x a mix of the drift setup's values by the steer amount ((stick + 1) / 2 - mostly fixed), so the
// flight stick scale (flight_stick) hardly reaches it (owner, 2026-11-28: "when i activate drift while flying it brings back
// the very sharp turns (only while drifting)"). The same scale below 60 fps; every plane's drift (the object does not name
// its racer; the CPU steer by feedback, and at 60 the force is unscaled as before). Checker: one '[plane drift]' line per FPS.
// SlAeroplane::UpdateYaw(dt) / UpdatePitch(dt) (guest 0x6e43b0 / 0x6e4484; out vector at r0, plane r1, dt r2): the turn and
// pitch pushes, each x dt. Owner, 2026-12-01: "fine tune flight handling in 60fps mode. Some Ring Races are almost impossible ...
// due to the wide turning angle". The original steps its physics at 1/30 s; at our 1/60 the plane turns slower - the 2026-11-28
// recordings of one NiGHTS turn: the view turned 1.8x faster at 30 than at 60 (fastest second 145 / 81 px) - something per step
// (most likely the body's angular damping) acting twice as often. The pushes x (physics rate / 30) ^ 0.85: 1.80 at 60, 1.28 at
// 40, 1 at 30, every plane. The 2026-11-28 stick / drift softening below 60 (which matched 30 to the slow 60) is off.
// Checker: '[plane] turn scale k at physics 1/n' once per rate.
float physics_hz_now() {
    const HostConfig& h = host_config();
    if (std::lround(h.light_debug) == 19) return 30.0f;
    const long rf = std::lround(h.race_fps);
    return h.physics_hz > 0 ? (rf >= 20 && rf != 60 ? (float)rf : h.physics_hz) : 30.0f;
}
template <void (*Orig)(CPUState*)>
void plane_turn_scaled(CPUState* c) {
    const uint32_t out = c->r[0];
    Orig(c);
    const float hz = physics_hz_now();
    if (hz <= 30.5f || !out) return;
    const float k = std::pow(hz / 30.0f, 0.85f);
    for (int i = 0; i < 4; ++i) {
        uint32_t u = ld32(out + 4 * i);
        float v;
        std::memcpy(&v, &u, 4);
        v *= k;
        std::memcpy(&u, &v, 4);
        st32(out + 4 * i, u);
    }
    static float told = 0.0f;
    if (told != hz) {
        told = hz;
        char m[100];
        std::snprintf(m, sizeof m, "[plane] turn scale %.2f at physics 1/%.0f (yaw and pitch)\n", k, hz);
        host_log(m);
    }
}
void plane_drift_forces(CPUState* c) {
    const uint32_t self = c->r[0];
    fn_006e54d4_orig(c);
    const long rf = std::lround(host_config().race_fps);
    if (rf < 20 || rf >= 60 || true) return;  // (off since 2026-12-01, with the flight stick scale: plane_turn_scaled)
    const float k = std::max(0.5f, 1.0f - 0.44f * (60.0f / (float)rf - 1.0f));
    float v;
    uint32_t u = ld32(self + 0x7c);
    std::memcpy(&v, &u, 4);
    v *= k;
    std::memcpy(&u, &v, 4);
    st32(self + 0x7c, u);
    static long told = 0;
    if (told != rf) {
        told = rf;
        char m[120];
        std::snprintf(m, sizeof m, "[plane drift] FPS %ld: drift turn force scaled by %.2f\n", rf, k);
        host_log(m);
    }
}
// Rumble (owner, 2026-11-28: "rumble should be working along-side controller support"). The mobile game keeps the console /
// PC rumble logic: Racer::PostRumbleEvent(type, setting) (guest 0x5758ac) -> MotionFXRumble::PostRumbleEvent, event id =
// type + 21 x setting on the SeAudio_RacerRumble_Def (Wwise's motion engine - a stub on mobile; XInput on PC). The rumble
// table (GameDatabase "Rumble" sheet, GetRumbleInfo(setting) guest 0x4e12cc: a 0x58-byte record, word 0 the setting, then
// one rumble event per type 0..20) names the event: kPlay_ / kStop_Rumble_Level_1..3 (+ _FallOff), kPlay_Rumble_Short_Sml /
// Med / Lrg - taken as indices 0..14 in that order (the strings' order in the binary; the checker logs the raw value). The
// player's events go to the platform (gl_push_rumble). Checker: '[rumble]' for the first 60 events and a count every 30 s.
constexpr uint32_t kGetRumbleInfo = 0x004e12cc;
// (2026-11-28 log: the table's values are guest pointers - 0x15235964 / 0x15235a24 - not indices: the event is found by the
// name at the pointer, a C string or a pointer to one; the checker logs the bytes there)
int rumble_event_of(uint32_t v, std::string* name) {
    static const char* const kEv[15] = {"Play_Rumble_Level_1", "Stop_Rumble_Level_1", "Play_Rumble_Level_1_FallOff", "Stop_Rumble_Level_1_FallOff",
                                        "Play_Rumble_Level_2", "Stop_Rumble_Level_2", "Play_Rumble_Level_2_FallOff", "Stop_Rumble_Level_2_FallOff",
                                        "Play_Rumble_Level_3", "Stop_Rumble_Level_3", "Play_Rumble_Level_3_FallOff", "Stop_Rumble_Level_3_FallOff",
                                        "Play_Rumble_Short_Sml", "Play_Rumble_Short_Med", "Play_Rumble_Short_Lrg"};
    const auto str_at = [](uint32_t p) {
        std::string s;
        if (p < 0x10000u || p > 0xfff00000u) return s;
        for (int i = 0; i < 48; ++i) {
            const uint8_t ch = ld8(p + i);
            if (!ch) break;
            if (ch < 32 || ch > 126) return std::string();
            s += (char)ch;
        }
        return s;
    };
    std::string s = str_at(v);
    if (s.size() < 6) s = str_at(ld32(v));
    if (s.size() < 6) s = str_at(ld32(v + 4));
    if (name) *name = s;
    const std::string bare = !s.empty() && s[0] == 'k' ? s.substr(1) : s;  // (kPlay_... as the binary's enum names)
    for (int i = 0; i < 15; ++i)
        if (bare == kEv[i]) return i;
    // other spellings in the table (2026-11-28 log: 'Play_Short_Med'): by its parts
    const bool stop = bare.rfind("Stop", 0) == 0, fall = bare.find("FallOff") != std::string::npos;
    if (bare.find("Short_Sml") != std::string::npos) return 12;
    if (bare.find("Short_Med") != std::string::npos) return 13;
    if (bare.find("Short_Lrg") != std::string::npos) return 14;
    for (int lv = 1; lv <= 3; ++lv)
        if (bare.find("Level_" + std::to_string(lv)) != std::string::npos) return (lv - 1) * 4 + (fall ? 2 : 0) + (stop ? 1 : 0);
    return -1;
}
void racer_post_rumble(CPUState* c) {
    const uint32_t racer = c->r[0], type = c->r[1], setting = c->r[2];
    const uint32_t kind = ld32(racer + 0xa4a8);  // (the player: not 7 / 9 - as flight_stick)
    if (kind != 7 && kind != 9 && type < 21) {
        const uint32_t info = guest_invoke(c, kGetRumbleInfo, {setting});  // (registers restored)
        const uint32_t raw = info ? ld32(info + 4 + 4 * type) : 0;
        std::string nm;
        const int ev = raw ? rumble_event_of(raw, &nm) : -2;
        if (ev >= 0 && ev <= 14) gl_push_rumble(ev);
        static int logged = 0, count = 0;
        static auto t0 = std::chrono::steady_clock::now();
        ++count;
        static const char* const kName[15] = {"Play L1", "Stop L1", "Play L1 FallOff", "Stop L1 FallOff", "Play L2", "Stop L2", "Play L2 FallOff",
                                              "Stop L2 FallOff", "Play L3", "Stop L3", "Play L3 FallOff", "Stop L3 FallOff", "Short Sml", "Short Med", "Short Lrg"};
        if (logged < 60) {
            ++logged;
            char b[300];
            std::snprintf(b, sizeof b, "[rumble] type %u setting %u -> value %08x '%s' -> event %d (%s); words there %08x %08x %08x, frame %llu\n", type,
                          setting, raw, nm.c_str(), ev, ev >= 0 && ev <= 14 ? kName[ev] : "?", raw ? ld32(raw) : 0, raw ? ld32(raw + 4) : 0,
                          raw ? ld32(raw + 8) : 0, (unsigned long long)gl_frame_count());
            host_log(b);
        }
        const auto now = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(now - t0).count() > 30.0) {
            host_log("[rumble] " + std::to_string(count) + " player rumble events in the last 30 s\n");
            t0 = now, count = 0;
        }
    }
    fn_005758ac_orig(c);
}
// The control mode (owner, 2026-11-28, with the gamepad offered: "still the same for controller. only O pauses"): UserOptions::
// GetControllerMode (guest 0x62dd2c) - 0 gamepad, 1 tilt, 2 touch (Racer::GetIsTiltyControl / GetIsTouchControl; 0 also for
// several local players) - is the saved choice; BehaviourHuman::UpdateControls and ControlSchemeList::GetPadSchemeList read
// the pad only in mode 0. The iOS build switched with the controller in its own (not shipped) code; here: 0 while a
// controller is connected, the saved choice otherwise. Checker: '[pad] control mode ...' at each change.
void controller_mode(CPUState* c) {
    const uint32_t opts = c->r[0];
    // no controller but the saved choice says gamepad (owner, 2026-11-28: "my controller is off now but the car is no longer
    // auto driving and touch controls are missing" - log: 'saved choice 0 gamepad': while a controller was connected this
    // override answered 0 and the game saved it into the profile): back to touch, in the profile too (UserOptions +0x1c,
    // the field this function reads; kept by the game's next save)
    if (!gl_gamepad_connected() && opts && ld32(opts + 0x1c) == 0) {
        st32(opts + 0x1c, 2);
        static int fixed = 0;
        if (fixed++ < 3) host_log("[pad] saved control mode was gamepad with no controller: set back to touch\n");
    }
    fn_0062dd2c_orig(c);
    const uint32_t saved = c->r[0];
    if (gl_gamepad_connected()) c->r[0] = 0;
    static int64_t last = -1;
    if ((int64_t)c->r[0] != last) {
        last = c->r[0];
        host_log("[pad] control mode " + std::to_string(c->r[0]) + " (saved choice " + std::to_string(saved) + (saved == 0 ? " gamepad" : saved == 1 ? " tilt" : saved == 2 ? " touch" : "") +
                 (gl_gamepad_connected() ? ", controller connected)\n" : ")\n"));
    }
}
// Checker: what reaches SlInput_Platform::InputCallback (guest 0x35b174) - key and joystick events (AInputEvent type 1 / 2,
// source 0x401 / 0x01000010) and what the game answered (1 = handled), every 5 s while there were any.
void input_callback_check(CPUState* c) {
    const uint32_t ev = c->r[0];
    fn_0035b174_orig(c);
    static int keys = 0, keys_h = 0, joys = 0, joys_h = 0, touches = 0;
    static auto t0 = std::chrono::steady_clock::now();
    const uint32_t type = guest::android::event_type(ev), src = guest::android::event_source(ev);
    if (type == 1) ++keys, keys_h += c->r[0] != 0;
    else if (src == 0x01000010u) ++joys, joys_h += c->r[0] != 0;
    else ++touches;
    const auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration<double>(now - t0).count() > 5.0) {
        if (keys + joys > 0)
            host_log("[pad] 5 s: " + std::to_string(keys) + " key events (" + std::to_string(keys_h) + " handled), " + std::to_string(joys) + " joystick (" +
                     std::to_string(joys_h) + " handled), " + std::to_string(touches) + " touch\n");
        keys = keys_h = joys = joys_h = touches = 0, t0 = now;
    }
}
void motionfx_stop_rumbling(CPUState* c) {
    gl_push_rumble(-1);
    fn_0055be0c_orig(c);
}
// AfterBurner with the PC environment (owner, 2026-11-28: "do it" - keep the Vita carrier for its collision, stop drawing it):
// SlModel::CmdRenderSegment (guest 0x6d2088; this = the SlModel, whose first word is its name hash) skipped for the Vita's
// carrier bake 86b5a9cb (se_entity_afterburn_bakeddefinition_assets_..._root_carrier) - the PC environment draws the carrier,
// both drawn z-fought (recording 15-54-00: the deck flipping planks / grey). The command's own step is kept: the work cursor
// (+0xd4) advances by the command's size (+2 of the command at +0xd0), as the function does after drawing. Dropping the
// entity instead removed the ground (round 3). Checker: '[hide] ...' every 600 skipped segments.
// (+ the Vita's cruisers bake 023e8793 - owner, same day: "a ship on the outer edge has flickering shadows", captures 6777-6792 by
// one of its ships: the PC environment holds those too)
constexpr uint32_t kHiddenCarrierModel = 0x86b5a9cbu, kHiddenCruisersModel = 0x023e8793u;
// Samba Studios' props the PC's pirate / wild west / Kong bakes hold (owner, 2026-12-18, "go ahead with the area swap": the PC has no instance
// of any of them - drawn twice with the bakes; saartplus_build TRACK_PC_MODELS samba, the bakes): not drawn on classic_d
constexpr uint32_t kSambaBakedProps[] = {
    0xcd3f6dc8u, 0x6954b1cfu, 0xceeb0601u, 0x2c8be440u, 0x48402bebu, 0xb77a0bacu, 0x91db6c39u, 0x27cab320u, 0x0f760bdeu, 0x16802f70u, 0xea41375cu,
    0x9db57bf0u, 0x7b9d310bu, 0x994f1703u, 0x1129784bu, 0xd6c10380u, 0xc8fce0fbu, 0x9dda6d60u, 0x02911e53u, 0xa903f417u, 0x7e857fc4u, 0x3d7d8bd4u};
std::atomic<bool> g_samba_hide{false};
// GameEffectBoost::Update(float) (ELF 0x4ff0e0): +0xc, the speed lines' amount, ramps toward (speed - base) / (top - base),
// 0 below the base speed (racer +0x9dac x k) - the lines showed only past that speed (owner, 2026-11-30: "still require a very
// high speed to show. I have to chain multiple boosts"). While the racer boosts (Racer::IsBoosting) the amount is at least
// kBoostLinesFloor; after a boost it falls on the game's own ramp.
constexpr float kBoostLinesFloor = 0.5f;
void boost_effect_update(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    fn_0050f0e0_orig(c);
    const uint32_t racer = self ? ld32(self) : 0;
    if (racer && guest_invoke(c, 0x00574e7c, {racer}) & 0xff) {  // Racer::IsBoosting() const
        float a;
        const uint32_t bits = ld32(self + 0xc);
        std::memcpy(&a, &bits, 4);
        if (!(a >= kBoostLinesFloor)) st32(self + 0xc, bits_f32(kBoostLinesFloor));
    }
    c->r[14] = lr;
}
// WaterManager::OnPostUpdate (guest 0x414500): queues the water work (WaterSceneTask::PostUpdate -> a render task) and, with
// byte +0x100 set, waits on the semaphore at +0xfc for it. Owner, 2026-12-01 (Burning Rangers with the PC environment, step 1):
// "game froze shortly into the track", "froze in about the same spot" - the drop into the water near -245 29 -160; hang reports:
// main thread in that wait, the water thread idle (no work), the render thread in SlRenderer::Sync waiting on the main one.
// The wait is registered here so the runtime's sem_wait gives up after 150 ms (guest_sync.cpp); checker '[water] end-of-frame
// wait timed out ...' with the manager's +0x100 / +0xf0 / +0xf2 and its list.
void water_post_update(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    water_sem_set(self ? self + 0xfc : 0);
    const uint64_t before = water_sem_timeouts();
    const uint32_t flag = self ? ld8(self + 0x100) : 0, buf = self ? ld8(self + 0xf0) : 0, pend = self ? ld8(self + 0xf2) : 0;
    fn_00414500_orig(c);
    c->r[14] = lr;
    const uint64_t after = water_sem_timeouts();
    if (after != before) {
        static int logged = 0;
        // (the task's +0x58 is not read: its getter 0x414158 pairs with 0x4141b0 in PostUpdate - likely a lock - not called here)
        if (logged++ < 40 || after % 300 == 0) {
            char b[220];
            std::snprintf(b, sizeof b, "[water] end-of-frame wait timed out (%llu so far, frame %llu): manager +0x100 %u, +0xf0 %u, +0xf2 %u, list +0x78 %08x\n",
                          (unsigned long long)after, (unsigned long long)gl_frame_count(), flag, buf, pend, self ? ld32(self + 0x78) : 0);
            host_log(b);
        }
    }
}
// checker [vischk] (owner, 2026-12-12, Dragon Canyon PC environment: "there were lots of invisible surfaces. including the wooden
// bridge. Create a checker that will find why these surfaces are invisible"): every model visibility command's verdict (the walker
// advances work +0xd4 by the command's size when it passes, sets it to the command's skip target when it fails - SlModel::
// CmdTestVisibilityNoSphere 0x6c03a8 +0x4f8..0x514), and why: the first instance's view test (+0x88: 1 out of view / under the
// pixel cull, 2 partly, 3 wholly in view), its final verdict (+0x8a), its visibility mask (+0x80), the camera's sector (work +0xdc).
// Plus the segments each model drew (CmdRenderSegment {hdr, u16 segment, u16 lod, material}). Every 600 frames while racing: per
// model, the commands that never passed with the reason, and the segments drawn - a surface missing all race shows as a command
// that never passed (and why), or as a segment never drawn.
struct VisRec { uint64_t tests = 0, pass = 0; uint32_t words[6] = {}; uint16_t r88 = 0, r8a = 0; uint32_t mask = 0, ninst = 0; int32_t sector = 0; };
std::mutex g_vischk_mu;
std::map<std::pair<uint32_t, uint32_t>, VisRec> g_vischk;  // (model hash, command address) -> verdicts
std::map<uint32_t, std::map<uint32_t, uint64_t>> g_vischk_seg;  // model hash -> segment -> draws
uint64_t g_vischk_next = 600;
void vischk_report() {  // g_vischk_mu held
    std::map<uint32_t, std::vector<std::pair<uint32_t, VisRec>>> never;
    std::map<uint32_t, std::array<uint64_t, 3>> per;  // model -> commands, tests, never-passed commands
    for (auto& kv : g_vischk) {
        auto& t = per[kv.first.first];
        ++t[0], t[1] += kv.second.tests;
        if (kv.second.pass == 0 && kv.second.tests >= 30) ++t[2], never[kv.first.first].push_back({kv.first.second, kv.second});
    }
    int models = 0;
    for (auto& kv : per) {
        if (models++ >= 80) break;
        auto sg = g_vischk_seg.find(kv.first);
        std::string segs;
        if (sg != g_vischk_seg.end())
            for (auto& x : sg->second) segs += " " + std::to_string(x.first);
        char b[300];
        std::snprintf(b, sizeof b, "[vischk] model %08x: %llu commands, %llu tests, %llu never passed; segments drawn:%s\n", kv.first,
                      (unsigned long long)kv.second[0], (unsigned long long)kv.second[1], (unsigned long long)kv.second[2],
                      segs.empty() ? " none" : segs.substr(0, 200).c_str());
        host_log(b);
        auto nv = never.find(kv.first);
        if (nv == never.end()) continue;
        int k = 0;
        for (auto& x : nv->second) {
            if (k++ >= 40) break;
            const VisRec& r = x.second;
            std::snprintf(b, sizeof b, "[vischk]   %08x never passed: cmd @%08x type %u words %08x %08x %08x %08x %08x; %llu tests; inst %u: view %u verdict %u mask %08x; sector %d\n",
                          kv.first, x.first, r.words[0] & 0xffff, r.words[1], r.words[2], r.words[3], r.words[4], r.words[5],
                          (unsigned long long)r.tests, r.ninst, r.r88, r.r8a, r.mask, r.sector);
            host_log(b);
        }
    }
    g_vischk.clear();
    g_vischk_seg.clear();
}
constexpr bool kVisChk = false;  // (off 2026-12-21: a lock and two map lookups per visibility test, ~2000 a frame - heat)
void vischk_note(uint32_t model, uint32_t w, uint32_t cmd, uint32_t d4) {
    if (!kVisChk) return;
    if (!host_config().racing_now || !w || !cmd) return;
    const uint32_t size = ld16(cmd + 2);
    const bool pass = ld32(w + 0xd4) == d4 + size;
    std::lock_guard<std::mutex> lk(g_vischk_mu);
    VisRec& r = g_vischk[{model, cmd}];
    ++r.tests;
    if (pass) {
        ++r.pass;
    } else {
        for (int i = 0; i < 6; ++i) r.words[i] = ld32(cmd + 4 * i);
        const uint32_t inst = ld32(w + 0xe8);
        r.ninst = ld32(w + 0xe4);
        if (inst && r.ninst) r.r88 = ld16(inst + 0x88), r.r8a = ld16(inst + 0x8a), r.mask = ld32(inst + 0x80);
        r.sector = (int32_t)ld32(w + 0xdc);
    }
    if (gl_frame_count() >= g_vischk_next) {
        g_vischk_next = gl_frame_count() + 600;
        vischk_report();
    }
}
// Ryo's fix (owner 2026-12-15: "when Ryo is at the edge of my screen he gets culled too early" - resolved): his scene entities' local cull
// spheres are r 1.00 (a default, for a car ~3.5 units long), so the sphere tree dropped him while his nose / tail was still on screen. His
// entities (SlSceneEntity::UpdateCullSphere: local sphere +0xc0 x world matrix +0x80 -> +0xd0) are found as the ones whose world sphere sits
// within 2.5 units of his models' place (vischk_wrap: g_ryo_pos), and their local radius is raised to at least kRyoCullR before the world
// sphere is made; the set is cleared when not racing (entities reallocated)
std::mutex g_ryo_mu;
float g_ryo_pos[3] = {0, 0, 0};
std::atomic<uint64_t> g_ryo_at{0};
std::set<uint32_t> g_ryo_ents;
std::atomic<uint32_t> g_ryo_n{0};  // (the set's size: every other track's calls take no lock)
// (the routine under this hook: fast_math's. Until 2026-12-24 this hook called the lifted original, undoing the hand-written one for every object on every
// track - 2.5 % of the drawing thread)
void (*g_cull_inner)(CPUState*) = fn_0039a638_orig;
constexpr float kRyoCullR = 2.5f;
void ryo_cull_sphere(CPUState* c) {
    const uint32_t e = c->r[0];
    if (e && g_ryo_n.load(std::memory_order_relaxed)) {
        std::lock_guard<std::mutex> lk(g_ryo_mu);
        if (!host_config().racing_now) g_ryo_ents.clear(), g_ryo_n = 0;
        else if (g_ryo_ents.count(e)) {
            float r0;
            const uint32_t u = ld32(e + 0xcc);
            std::memcpy(&r0, &u, 4);
            if (r0 >= 0.5f && r0 < kRyoCullR) { const float r1 = kRyoCullR; uint32_t v; std::memcpy(&v, &r1, 4); st32(e + 0xcc, v); }
        }
    }
    g_cull_inner(c);
    if (!e || !host_config().racing_now) return;
    auto F = [](uint32_t a) { float v; const uint32_t u = ld32(a); std::memcpy(&v, &u, 4); return v; };
    const uint64_t now = gl_frame_count(), at = g_ryo_at.load(std::memory_order_relaxed);
    if (!at || now - at > 2) return;
    std::lock_guard<std::mutex> lk(g_ryo_mu);
    if (g_ryo_ents.count(e) || g_ryo_ents.size() >= 16) return;
    const float dx = F(e + 0xd0) - g_ryo_pos[0], dy = F(e + 0xd4) - g_ryo_pos[1], dz = F(e + 0xd8) - g_ryo_pos[2];
    if (dx * dx + dy * dy + dz * dz <= 2.5f * 2.5f) g_ryo_ents.insert(e), g_ryo_n = (uint32_t)g_ryo_ents.size();
}
template <void (*Inner)(CPUState*)>
void vischk_wrap(CPUState* c) {
    const uint32_t model = c->r[0], w = c->r[2];
    const uint32_t cmd = w ? ld32(w + 0xd0) : 0, d4 = w ? ld32(w + 0xd4) : 0;
    Inner(c);
    const uint32_t mh = model ? ld32(model) : 0;
    // Ryo's models (car / boat / plane / skeleton / body): their place for ryo_cull_sphere
    if (mh == 0xfb365d4bu || mh == 0xae58f0a8u || mh == 0x03ad0d1bu || mh == 0x3a99544fu || mh == 0xeb270fb5u) {
        if (const uint32_t in0 = w ? ld32(w + 0xe8) : 0) {
            std::lock_guard<std::mutex> lk(g_ryo_mu);
            for (int k = 0; k < 3; ++k) { const uint32_t u = ld32(in0 + 0x70 + 4 * k); std::memcpy(&g_ryo_pos[k], &u, 4); }
            g_ryo_at = gl_frame_count();
        }
    }
    vischk_note(mh, w, cmd, d4);
}
// SlModelSegment_Platform::KickDraw (r0 = segment; segment +0x28 -> index stream, +0x10 its stride): 2 -> GL_UNSIGNED_SHORT, else
// GL_UNSIGNED_BYTE with the first index as the byte offset. A stride-4 stream (tools/vita_convert.py convert_model keeps 32-bit
// index buffers - Dragon Canyon's PC environment bake) gets its draw turned into GL_UNSIGNED_INT (gles_host glDrawElements).
void kick_draw(CPUState* c) {
    const uint32_t seg = c->r[0];
    const uint32_t ib = seg ? ld32(seg + 0x28) : 0;
    const bool wide = ib && ld32(ib + 0x10) == 4;
    if (wide) gl_index32_next(true);
    fn_006d4884_orig(c);
    if (wide) gl_index32_next(false);
}
// Seasonal Shrines' model sets, one per season (saartplus_build PC_STATIC_MODELS; owner, 2026-12-21): every set is in the scene, only the current
// season's is drawn - and so only it casts shadows.
constexpr struct { uint32_t model; int season; } kSeasonModels[] = {
    {0x4a386045u, 0}, {0x626f77d4u, 0},  // the spring set, its ground decals (the Vita's names)
    {0xdc875125u, 1}, {0x1a20af49u, 1},  // summermodel, summerdecal
    {0x6557ed06u, 2}, {0x7f47557eu, 2},  // autumnmodel, autumndecal
};
bool out_of_season(uint32_t mh) {
    for (const auto& m : kSeasonModels)
        if (m.model == mh) return m.season != gl_season();
    return false;
}
void cmd_render_segment(CPUState* c) {
    const uint32_t model = c->r[0];
    const uint32_t mh = model ? ld32(model) : 0;
    bool samba_prop = false;
    if (g_samba_hide.load(std::memory_order_relaxed))
        for (uint32_t x : kSambaBakedProps) samba_prop = samba_prop || mh == x;
    if (g_samba_hide.load(std::memory_order_relaxed) && std::lround(host_config().light_debug) == 47) {
        // (LIGHT DEBUG 47 NO HOUSES - A/B, owner 2026-12-19: FPS drops in the canal; [skinview] ~100 dancing houses skinned a frame, [skinvis]
        // ~95 % of them in view: the houses not drawn, so not skinned or uploaded either)
        static const uint32_t kHouses[] = {0x684d0df4u, 0x2894998au, 0x7eaecffcu, 0xec205474u, 0x3f755915u, 0x3dcea90fu, 0xcf156041u, 0xa0ad3384u,
                                           0x24df863eu, 0x95acfa03u, 0x52e0be62u, 0xe6629e4cu, 0x96de2381u, 0x20aeed63u, 0x2b09c120u, 0x109d9b56u,
                                           0x1a0b4666u, 0x1b0ceb8fu, 0x9e01c74bu};
        for (uint32_t x : kHouses) samba_prop = samba_prop || mh == x;
    }
    if (out_of_season(mh)) {
        const uint32_t w = c->r[2];
        st32(w + 0xd4, ld32(w + 0xd4) + ld16(ld32(w + 0xd0) + 2));
        c->r[15] = c->r[14];  // return
        return;
    }
    if (mh == kHiddenCarrierModel || mh == kHiddenCruisersModel || samba_prop) {
        const uint32_t w = c->r[2];
        st32(w + 0xd4, ld32(w + 0xd4) + ld16(ld32(w + 0xd0) + 2));
        static uint64_t skipped = 0;
        if (++skipped % 600 == 1) host_log("[hide] Vita carrier / cruisers bakes: " + std::to_string(skipped) + " segment draws skipped so far\n");
        c->r[15] = c->r[14];  // return
        return;
    }
    if (kVisChk && host_config().racing_now && c->r[2]) {  // [vischk]: the segments each model drew
        const uint32_t cmd = ld32(c->r[2] + 0xd0);
        if (cmd) {
            std::lock_guard<std::mutex> lk(g_vischk_mu);
            ++g_vischk_seg[mh][ld16(cmd + 4)];
        }
    }
    gl_model_next(mh);
    fn_006d2088_orig(c);
    gl_model_next(0);
}
// GameState_RestartRace::OnEnter (guest 0x507ebc): a race restart (owner, 2026-12-11: the rolling stones' cached shadows and the CPU
// racers' "inline blinking" on restart - the camera-time test for a restart never fired)
// START LAP (test option; owner, 2026-12-12: "if we can get this lap thing working, it will benefit us greatly when doing other tracks"):
// TriggerPhantomManager::OnUpdate (guest 0x40149c) runs TriggerToLap(this[0xb0], this[0xb8]) whenever this[0xb0] != -1, then clears it -
// the game's own skip-to-lap: for each racer, laps 0 .. N-1 set (RacerStats::SetCurrentLap) and that lap's trigger phantoms forced along
// the track (the route switches: Ocean View's water section on lap 3), InitStartingGrid(N + 1), with this[0xb8] != 0 every racer's
// stats reset onto lap N. Here: N = START LAP - 1, once a race (again after a restart), on its first update while racing.
// (armed by RaceHandler::StartRace, after the race's own setup - build 013224 did it at the first update after loading and the race's
// setup put everyone back on lap 1: owner, "started on lap 1")
std::atomic<bool> g_startlap_armed{false};
// (Quick Race on Dragon Canyon starts on lap 3 - owner, 2026-12-15: "set dragon canyon to lap 3 so i can view the bridge breaking. it should
// work out better than ocean view since the starting grid doesnt move"; test only: quick_race_active, the START LAP setting otherwise)
constexpr int kDcTestStartLap = 1;  // (1: off - owner, 2026-12-15 "reset DC to 3 lap race"; 2 was the test: the grid sits behind the line - crossing it right after GO counts a lap; 3 ended the race, owner 2026-12-15)
int start_lap_now() {
    const int s = (int)std::lround(host_config().start_lap);
    if (s > 1) return s;
    return quick_race_active() && gl_dragon_canyon() ? kDcTestStartLap : 1;
}
// (armed when the player's racer first moves - the GO: build 013515's RaceHandler::StartRace is not called in this race mode, no line)
void startlap_arm_on_go(CPUState* c, uint32_t racer) {
    static uint32_t seen_restarts = ~0u;
    static bool moved = false;
    if (!host_config().racing_now || gl_race_restarts() != seen_restarts) seen_restarts = gl_race_restarts(), moved = false;
    if (moved || start_lap_now() <= 1) return;
    const auto fl_u = [](uint32_t u) { float x; std::memcpy(&x, &u, 4); return x; };
    if (fl_u(guest_invoke(c, kRacerSpeedMps, {racer})) > 2.0f) {
        moved = true;
        g_startlap_armed = true;
        host_log("[startlap] the player's racer moved (GO)\n");
    }
}
void race_start(CPUState* c) {
    fn_0058b094_orig(c);
    g_startlap_armed = true;
    host_log("[startlap] RaceHandler::StartRace\n");
}
// Race of Ages, the endless respot before the ring at the end of lap 2 (owner, 2026-12-24: "The race is stuck in an infinite loop. The teleport at the end of
// the track is acting like the racers are falling off the map"). RacerHandOfGod::UpdateHandOfGod (this: + 0x14 racer, + 0x3c the track distance of its last
// update, -1 = none) respots a racer whose track distance jumps by more than the track's TrackJumpTestLimit (500; the PC's too). When the leader starts lap 3
// the track's trigger switches lap 2's racing lines off for everybody; a racer still on lap 2's last road is moved to lap 3's line there, 2350 further on: a
// "jump" (4542 -> 2407 -> 4759: first matched to the wrong line, then to the right one). The respot puts it back, the same two matches follow, and so on for
// good. Here: (1) the line that distance was measured on switched off since (racing line + 0xc, 0x80, Navigation::DisableRacingLinesUsingMarker) -> no last
// distance for a second; (2) a racer respotted by this check is not respotted for a jump again within 6 s and 60 units. Every other jump, and the height and
// world limits, as before.
struct HandOfGodState { uint32_t line = 0; uint64_t until = 0, rescued = 0; float at[3] = {}; };
std::map<uint32_t, HandOfGodState> g_hog;  // by racer (the game thread's)
void racer_at(uint32_t racer, float* p) {
    const uint32_t vt = ld32(racer + 0x9d88), body = vt == 1 ? ld32(racer + 0x27c8) : vt == 2 ? ld32(racer + 0x4f18) : ld32(racer + 0x78);
    for (int k = 0; k < 3; ++k) { const uint32_t v = body ? ld32(body + 0xc0 + 4 * k) : 0; std::memcpy(&p[k], &v, 4); }
}
void hand_of_god_update(CPUState* c) {
    constexpr uint32_t kNone = 0xbf800000u;  // -1
    const uint32_t self = c->r[0], racer = ld32(self + 0x14);
    if (!racer) { fn_005a00b0_orig(c); return; }
    if (!host_config().racing_now && !g_hog.empty()) g_hog.clear();
    HandOfGodState& l = g_hog[racer];
    const uint64_t now = gl_frame_count();
    const uint32_t line = ld32(racer + 0xa210 + 0x30), was = ld32(self + 0x3c);
    if (l.line && l.line != line && was != kNone && (ld32(l.line + 0xc) & 0x80)) {
        l.until = now + 60, l.line = 0;
    }
    bool skip = now < l.until;
    if (!skip && l.rescued && now - l.rescued < 360) {
        float p[3];
        racer_at(racer, p);
        const float x = p[0] - l.at[0], y = p[1] - l.at[1], z = p[2] - l.at[2];
        skip = x * x + y * y + z * z < 60.0f * 60.0f;
    }
    if (skip) st32(self + 0x3c, kNone);
    const uint32_t before = ld32(self + 0x3c);
    fn_005a00b0_orig(c);
    if (ld32(self + 0x3c) != before || !l.line) l.line = line;
}
void request_respot(CPUState* c) {
    if (c->r[14] == 0x005a03fcu) {  // (hand_of_god_update's check)
        HandOfGodState& l = g_hog[c->r[0]];
        l.rescued = gl_frame_count();
        racer_at(c->r[0], l.at);
    }
    fn_0057b418_orig(c);
}
void trigger_phantom_update(CPUState* c) {
    const uint32_t self = c->r[0];
    const int lap = start_lap_now();
    if (lap > 1 && g_startlap_armed.exchange(false) && ld32(self + 0xb0) == 0xffffffffu) {
        // (TriggerToLap(lap, 0): laps 0 .. lap-1 set in turn with their triggers forced - the counter ends on lap-1 (0-based) = START LAP.
        // Build 014032's TriggerToLap(lap - 1, 1) put the event offset on every racer (RacerStats +0x144 = -N, +4 += N): owner, "its showing
        // lap 0" - and the track's lap triggers read that offset lap: Ocean View's ground did not fall for the water)
        st32(self + 0xb0, (uint32_t)lap);
        st32(self + 0xb8, 0);
        host_log("[startlap] race starts on lap " + std::to_string(lap) + " (TriggerToLap " + std::to_string(lap) + ", no offset)\n");
    }
    autorace_force_triggers(c, self);
    fn_0040149c_orig(c);
}
void race_restart_enter(CPUState* c) {
    host_log("[race] restart\n");
    gl_race_restart();
    fn_00507ebc_orig(c);
}
extern std::atomic<uint32_t> g_startlap_racer;
// Chilly Castle's sky, moon and northern lights by its weather (owner, 2026-12-23: "lap 3 didnt look much different"): the scene holds two folders, LightingBlizzard
// (the dark blizzard sky) and LightingMoonlight (the purple night sky, the moon, the Aurora particles), both on at load, the blizzard sky in front. The game
// swaps them by its moonlight_lap2 markers on the console; mobile never sets that up (Track::InitLightSetAnims has no caller). Here: the folder's switch,
// bit 0 of its node flags, with the game's own SeNodeBase::ModifyNodeBaseFlags - as its triggers do. Looked up again each time: nothing kept over a reload.
void bh_weather_folders(CPUState* c) {
    const int w = gl_bh_weather();
    static int applied = -1;
    static uint64_t next = 0;
    if (w < 0) { applied = -1; return; }
    const uint64_t f = gl_frame_count();
    if (w == applied && f < next) return;
    next = f + 60, applied = w;
    static uint32_t str[3] = {0, 0, 0};
    // (LightingMoonlight_Blends, the parent of the last, is off in the scene file itself: nothing below it is active until it is on - owner, 2026-12-23:
    // "skybox was basically black", capture 4658 without the sky, the moon or the lights. It holds only that folder)
    constexpr const char* kNames[3] = {"LightingBlizzard", "LightingMoonlight_Blends", "LightingMoonlight"};
    const uint32_t r0 = c->r[0], r1 = c->r[1], r2 = c->r[2], r3 = c->r[3], lr = c->r[14];
    for (int i = 0; i < 3; ++i) {
        if (!str[i]) {
            const uint32_t s = guest_malloc(32), t = guest_strdup(kNames[i]);
            if (!s || !t) continue;
            guest_invoke(c, 0x0034a950, {s, t});  // SlStringT<char>(char const*)
            str[i] = s;
        }
        const uint32_t node = guest_invoke(c, 0x00617d54, {str[i]});  // FindFolderFromName
        const bool on = (i > 0) == (w > 0), is = node && (ld32(node + 0xc) & 1);
        if (node && on != is) guest_invoke(c, 0x00347468, {node, on ? 1u : 0u, on ? 0u : 1u});
        if (!node || on != is) {
            static int logged = 0;
            char b[160];
            std::snprintf(b, sizeof b, "[weather] folder %s: node %08x hash %08x, %s -> %s\n", kNames[i], node, node ? ld32(node + 0x14) : 0, is ? "on" : "off", !node ? "NOT FOUND" : (ld32(node + 0xc) & 1) ? "on" : "off");
            if (++logged <= 40) host_log(b);
        }
    }
    c->r[0] = r0, c->r[1] = r1, c->r[2] = r2, c->r[3] = r3, c->r[14] = lr;
}
void racer_update(CPUState* c) {
    bh_weather_folders(c);
    const uint32_t racer = c->r[0];
    if (racer && racer == g_startlap_racer.load()) show_off_plane(c, racer);
    if (racer && racer == g_startlap_racer.load()) startlap_arm_on_go(c, racer);  // (whoever drives it - AI or the player)
    if (racer && racer == g_startlap_racer.load()) quick_race_ai_back(c, racer);  // (QUICK RACE AI switched off mid-race: the player drives again)
    else if (racer && !host_config().quick_race_ai && quick_race_active()) {  // (checker: the player's racer never reaching this hook)
        static uint64_t seen = 0;
        if (gl_frame_count() > seen + 600) { seen = gl_frame_count(); host_log("[quickrace] racer_update: racer " + std::to_string(racer) + ", the player's " + std::to_string(g_startlap_racer.load()) + "\n"); }
    }
    fn_00594718_orig(c);
    cpu_stuck_check(c, racer);
    if (racer) {  // (every track since 2026-12-25: the karts' own lights, gl_kart_light) (+ Dream Valley's karts-only shadows) (Galactic Parade's PC bridges: every racer's body position - body as jump_check, by drive mode)
        const uint32_t dm = ld32(racer + 0x9d88);
        const uint32_t body = dm == 1 ? ld32(racer + 0x27c8) : dm == 2 ? ld32(racer + 0x4f18) : ld32(racer + 0x78);
        if (body) {
            float pos[3];
            for (int k = 0; k < 3; ++k) { const uint32_t u = ld32(body + 0xc0 + 4 * k); std::memcpy(&pos[k], &u, 4); }
            gl_racer_pos(racer, pos);
        }
    }
}
void jump_check(CPUState* c, uint32_t racer, uint64_t frame, float speed, float air, uint32_t vt) {
    static bool up = false;
    static uint64_t f0 = 0;
    static float y0 = 0, ymax = 0, v0[3] = {}, s0 = 0, nose = 0, airmax = 0;
    // (owner, 2026-11-28: back to the ramps - the same ramp compared across races: track, character, takeoff point; the
    // flight's peak upward speed, largest tilt from upright and the nose at landing)
    static float p0[3] = {}, vymax = 0, tilt = 0, land_nose = 0;
    static int logged = 0;
    const auto fl = [](uint32_t a) { float x; uint32_t u = ld32(a); std::memcpy(&x, &u, 4); return x; };
    // (body by drive mode, racer + 0x9d88: 0 car, 1 boat, 2 plane - as GetPhysPosition; the transform type vt counts the
    // plane as 1: the first build read the boat's body for planes)
    const uint32_t dm = ld32(racer + 0x9d88);
    const uint32_t body = dm == 1 ? ld32(racer + 0x27c8) : dm == 2 ? ld32(racer + 0x4f18) : ld32(racer + 0x78);
    if (!body || dm == 2) { up = false; return; }  // (planes fly: not a jump)
    const float y = fl(body + 0xc4);
    // nose angle: the matrix row with the largest horizontal length taken as forward; its y against horizontal
    float best = 0, ang = 0;
    for (uint32_t r : {0x90u, 0xa0u, 0xb0u}) {
        const float x = fl(body + r), yy = fl(body + r + 4), z = fl(body + r + 8);
        const float h = std::sqrt(x * x + z * z);
        if (h > best) best = h, ang = std::atan2(yy, h) * 57.29578f;
    }
    // tilt: the matrix row most nearly vertical taken as the body's up; its angle from world up
    float upy = 0;
    for (uint32_t r : {0x90u, 0xa0u, 0xb0u}) {
        const float x = fl(body + r), yy = fl(body + r + 4), z = fl(body + r + 8);
        const float l = std::sqrt(x * x + yy * yy + z * z);
        if (l > 1e-4f && std::fabs(yy) / l > upy) upy = std::fabs(yy) / l;
    }
    const float tilt_now = std::acos(std::min(1.0f, upy)) * 57.29578f;
    const uint32_t pb_ = guest_invoke(c, kRacerPhysBody, {racer});
    const float vy_now = pb_ ? fl(pb_ + 0x184) : 0.0f;
    if (!up && air > 0.0f) {
        up = true, f0 = frame, y0 = ymax = y, s0 = speed, nose = ang, airmax = air;
        for (int i = 0; i < 3; ++i) v0[i] = pb_ ? fl(pb_ + 0x180 + 4 * i) : 0.0f;
        p0[0] = fl(body + 0xc0), p0[1] = y, p0[2] = fl(body + 0xc8), vymax = vy_now, tilt = tilt_now;
    } else if (up && air > 0.0f) {
        ymax = std::max(ymax, y), airmax = std::max(airmax, air), vymax = std::max(vymax, vy_now), tilt = std::max(tilt, tilt_now);
        if (std::fabs(ang) > std::fabs(nose)) nose = ang;
        land_nose = ang;
    } else if (up) {
        up = false;
        if (airmax < 0.25f || logged >= 300) return;  // (bumps)
        ++logged;
        const HostConfig& hc = host_config();
        const int rf = (int)std::lround(hc.race_fps);
        std::string track, who = "?";
        {
            std::lock_guard<std::mutex> lk(g_loading_mu);
            track = g_loading_folder;
        }
        if (const uint32_t info = ld32(racer + 0x20)) {
            who.clear();
            for (uint32_t a = ld32(info + 0x10); a && who.size() < 24; ++a) {
                const char ch = (char)ld8(a);
                if (!ch) break;
                who += ch;
            }
        }
        char b[420];
        std::snprintf(b, sizeof b, "[jump] %s %s at %.0f %.0f %.0f, frames %llu-%llu: takeoff %.1f m/s, velocity %.1f %.1f %.1f, peak up %.1f m/s, rose %.1f, air %.2f s, "
                      "steepest nose %+.0f deg, landing nose %+.0f, most tilt %.0f deg, vehicle %u, physics 1/%d\n",
                      track.c_str(), who.c_str(), p0[0], p0[1], p0[2], (unsigned long long)f0, (unsigned long long)frame, s0, v0[0], v0[1], v0[2],
                      vymax, ymax - y0, airmax, nose, land_nose, tilt, vt,
                      std::lround(hc.light_debug) == 19 ? 30 : hc.physics_hz > 0 ? (rf >= 20 && rf != 60 ? rf : (int)hc.physics_hz) : 30);
        host_log(b);
    }
}
void vehicle_check(CPUState* c, uint32_t racer) {
    static std::deque<VehSample> hist;
    static int stops = 0, changes = 0;
    static uint32_t last_racer = 0;
    const auto f = [](uint32_t u) { float x; std::memcpy(&x, &u, 4); return x; };
    VehSample s;
    s.t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    s.frame = gl_frame_count();
    s.speed = f(guest_invoke(c, kRacerSpeedMps, {racer}));
    s.ts = guest_invoke(c, kRacerTransformState, {racer});
    s.vt = guest_invoke(c, kRacerTransformType, {racer});
    s.surf = guest_invoke(c, kRacerSurfaceType, {racer});
    s.flags = guest_invoke(c, kRacerSurfaceFlags, {racer});
    s.slow = f(guest_invoke(c, kRacerSlowdown, {racer}));
    s.air = f(guest_invoke(c, kRacerTimeInAir, {racer}));
    if (racer != last_racer || (!hist.empty() && s.t - hist.back().t > 0.25)) hist.clear();  // a new race, a pause
    last_racer = racer;
    char b[260];
    if (!hist.empty() && (hist.back().ts != s.ts || hist.back().vt != s.vt) && changes < 60) {
        ++changes;
        std::snprintf(b, sizeof b, "[vehicle] frame %llu: transform state %u -> %u, vehicle type %u -> %u at %.1f m/s, surface %u flags %08x, air %.2f s\n",
                      (unsigned long long)s.frame, hist.back().ts, s.ts, hist.back().vt, s.vt, s.speed, s.surf, s.flags, s.air);
        host_log(b);
    }
    // Flight handling (owner, 2026-11-14: NiGHTS - "while flying I can hardly turn"): in plane form (vehicle type 1; the
    // GetInputSteer mode at racer + 0x9d88: 0 car / 2 boat read input structs, the plane gets a constant 0 - so the first
    // [fly] checker read 0 throughout) the touch stick against the camera's turn rate (gl_flight_sample)
    gl_flight_sample(s.frame, s.speed, s.air, s.vt);  // (every form, its type shown: which type is the plane is settled by the log)
    jump_check(c, racer, s.frame, s.speed, s.air, s.vt);
    hist.push_back(s);
    while (!hist.empty() && s.t - hist.front().t > 1.2) hist.pop_front();
    if (stops >= 12 || std::fabs(s.speed) >= 3.0f) return;
    const VehSample* fast = nullptr;
    for (const VehSample& h : hist)
        if (s.t - h.t <= 0.6 && std::fabs(h.speed) > 12.0f) { fast = &h; break; }
    if (!fast) return;
    ++stops;
    std::snprintf(b, sizeof b, "[vehicle stop] %.1f -> %.1f m/s in %.2f s (frame %llu); samples (frame: m/s, transform state / vehicle type, surface / flags, slowdown, air s):\n",
                  fast->speed, s.speed, s.t - fast->t, (unsigned long long)s.frame);
    std::string out = b;
    for (const VehSample& h : hist) {
        std::snprintf(b, sizeof b, "  %llu: %.1f, %u/%u, %u/%08x, %.2f, %.2f\n", (unsigned long long)h.frame, h.speed, h.ts, h.vt, h.surf, h.flags, h.slow, h.air);
        out += b;
    }
    host_log(out);
    hist.clear();
}
// MFi controllers with the game's official layout (owner, 2026-11-16): ControlSchemeList::Init(type) gives the gamepad types
// (2, 3) the Android scheme, Init_GamePad(0); the iOS build's own MFi scheme, Init_iOSGamepad_Extended (0x44bd70: the
// Android scheme with the actions in iOSGamepad_Extended_Config overwritten, then copied to the three vehicle forms), is in
// the binary but never called. Taken instead when its table is filled (the game's static initialisers fill it; first record
// = an action id below 0x3b, the end mark) - else the Android scheme as before, logged.
constexpr uint32_t kInitIOSGamepadExtended = 0x0045bd70;
constexpr uint32_t kIOSGamepadExtendedConfig = 0x00a3bf14 + 0x10000;
void control_scheme_init(CPUState* c) {
    const uint32_t type = c->r[1];
    if (type == 2 || type == 3) {
        const uint32_t first = ld32(kIOSGamepadExtendedConfig);
        static int logged = 0;
        // OFF (owner, 2026-11-28: with the pad in controller mode, "acceleration/braking still broken" - '[pad] 2 s driving:
        // throttle max 0.00' throughout; the layout's dump binds its actions to other button codes - action 0 0x8000, 1 0x2000
        // - than our Android events give): the Android gamepad scheme, made for these events. (Kept for its dump.)
        constexpr bool kUseIOSLayout = false;
        if (kUseIOSLayout && first < 0x3b) {
            // checker: the layout's records (action id, then the first words of its binding), once
            static bool dumped = false;
            if (!dumped) {
                dumped = true;
                std::string out = "[pad] iOS MFi layout records (action: binding words):\n";
                for (uint32_t r = kIOSGamepadExtendedConfig, k = 0; k < 64 && ld32(r) < 0x3b; r += 0x124, ++k) {
                    char b[200];
                    std::snprintf(b, sizeof b, "  %2u: %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n", ld32(r), ld32(r + 4), ld32(r + 8), ld32(r + 12),
                                  ld32(r + 16), ld32(r + 20), ld32(r + 24), ld32(r + 28), ld32(r + 32), ld32(r + 36), ld32(r + 40));
                    out += b;
                }
                host_log(out);
            }
            if (logged++ < 4) host_log("[pad] control scheme " + std::to_string(type) + ": the iOS MFi layout (iOSGamepad_Extended_Config, first action " + std::to_string(first) + ")\n");
            guest_invoke(c, kInitIOSGamepadExtended, {c->r[0]});
            // return to the caller (owner, 2026-11-28: crash as the race handed over control - first run of this path:
            // 'call at 0x0045c218 returned to 0x0045c1e8' - the override returned without setting pc = lr)
            c->r[15] = c->r[14];
            return;
        }
        if (logged++ < 4) host_log("[pad] control scheme " + std::to_string(type) + ": iOS MFi table empty (first word " + std::to_string(first) + "), Android gamepad scheme\n");
    }
    fn_0045bcc4_orig(c);
}

// Touch drift / brake (owner, 2026-11-16: "sometimes it thinks I'm braking instead of drift so I keep going straight and
// crash"): mobile's drift button is the brake (control function 1), and the car brakes when the press starts without
// enough steering. While a finger is on the steering pad (gl_steer_touch_active) BehaviourHuman::UpdateControls' brake
// amount goes to Racer::HandleInputDrift instead (0 to HandleInputBrake): the press drifts once the stick is turned, never
// brakes. No finger on the stick: the button brakes as before. Cars and boats ([racer+0x9d88] 0 / 1); planes unchanged.
// Checker: each press (brake or drift amount over 0.5) logged with what was passed on and the vehicle's drift state
// 1, 5 and 15 frames later (car: [[[racer+0x78]+0x338]+0x3c], 2-4 = drifting - Racer::IsHoldingDrift; boat:
// [[racer+0x27c8]+0x588], 1-2).
uint32_t g_hu_racer = 0;
bool g_hu_on = false;
float g_hu_brake = 0.0f, g_hu_drift = 0.0f, g_hu_sent_b = 0.0f, g_hu_sent_d = 0.0f;
float f_of(uint32_t u) { float f; std::memcpy(&f, &u, 4); return f; }
uint32_t u_of(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }
uint32_t drift_state(uint32_t racer, uint32_t type) {
    if (type == 0) {
        const uint32_t car = ld32(racer + 0x78), st = car ? ld32(car + 0x338) : 0;
        return st ? ld32(st + 0x3c) : 0xff;
    }
    const uint32_t boat = ld32(racer + 0x27c8);
    return boat ? ld32(boat + 0x588) : 0xff;
}
void handle_input_brake(CPUState* c) {
    if (g_hu_racer && c->r[0] == g_hu_racer) {
        g_hu_brake = f_of(c->r[1]);
        if (g_hu_on && g_hu_brake > 0.0f) c->r[1] = 0;
        g_hu_sent_b = f_of(c->r[1]);
    }
    fn_00583d08_orig(c);
}
// Controller checker (owner, 2026-11-28: with the pad "turning and stunts seem to work but acceleration does not", "same for
// braking"): the player's throttle / brake / drift as the game hands them to the racer, the largest each 2 s while a controller
// is connected and the player drives.
float g_pad_acc_max = 0.0f, g_pad_brk_max = 0.0f, g_pad_drf_max = 0.0f;
uint32_t g_rumble_racer = 0;  // the player's racer in any form (human_update_controls), for the rumble's throttle
float g_rumble_throttle = 0.0f;
void handle_input_accel(CPUState* c) {
    if (g_hu_racer && c->r[0] == g_hu_racer) g_pad_acc_max = std::max(g_pad_acc_max, std::fabs(f_of(c->r[1])));
    if (g_rumble_racer && c->r[0] == g_rumble_racer) g_rumble_throttle = std::fabs(f_of(c->r[1]));
    fn_00583b00_orig(c);
}
void handle_input_drift(CPUState* c) {
    if (g_hu_racer && c->r[0] == g_hu_racer) {
        g_hu_drift = f_of(c->r[1]);
        if (g_hu_on && g_hu_brake > g_hu_drift) c->r[1] = u_of(g_hu_brake);
        g_hu_sent_d = f_of(c->r[1]);
    }
    fn_00583f28_orig(c);
}
// Driving rumble (owner, 2026-11-28: "I was hoping it was tied to acceleration, hitting boosts, getting hit"), from the
// player's speed each update (Racer speed, guest 0x5728f0) and the throttle the game gave the racer:
// - engine: a hum with the controller only, 0.10 + 0.22 x throttle x min(speed / 50, 1) (m/s)
// - boost: speed rising faster than 30 m/s per second above 12 m/s (boost pads, drift / stunt / start boosts) - a 0.8 pulse
//   held 0.15 s, fading over 0.45 s (at most every 0.4 s)
// - hit: speed falling faster than 45 m/s per second from above 8 m/s, not braking - a sharp 1.0 jolt, 0.05 s, fading 0.3 s
//   (walls, weapons; at most every 0.3 s)
// Checker: '[rumble] 10 s: ...' (boosts, hits, mean engine level, largest rise / fall).
void driving_rumble(CPUState* c, uint32_t racer) {
    static uint32_t last_racer = 0;
    static double last_t = 0, last_boost = 0, last_hit = 0, t_log = 0, eng_sum = 0, rise_max = 0, fall_max = 0;
    static float last_v = 0;
    static int boosts = 0, hits = 0, n = 0;
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const float v = f_of(guest_invoke(c, kRacerSpeedMps, {racer}));
    if (racer != last_racer || t - last_t > 0.25 || !(v == v)) {
        last_racer = racer, last_t = t, last_v = v == v ? v : 0.0f;
        return;
    }
    const double dt = t - last_t;
    if (dt < 0.008) return;
    const double acc = (v - last_v) / dt;
    last_t = t, last_v = v;
    const bool pad = gl_gamepad_connected();
    const float eng = pad ? 0.10f + 0.22f * g_rumble_throttle * std::min(v / 50.0f, 1.0f) : 0.0f;
    if (pad) gl_rumble_engine(eng);
    // (2026-11-28 log: 6-11 'boosts' per 10 s with one-update rises, and rises / falls up to 2000 m/s per s - respots): a boost
    // is a rise above 30 m/s per s held for 0.12 s that gained 6 m/s or more; a hit a fall above 45 m/s per s; any change above
    // 600 m/s per s (a respot / teleport) is neither
    static double rise_start = -1, rise_gain = 0;
    const bool jump = std::fabs(acc) > 600.0;
    if (!jump && acc > 30.0 && v > 12.0f) {
        if (rise_start < 0) rise_start = t - dt, rise_gain = 0;
        rise_gain += acc * dt;
        if (t - rise_start >= 0.12 && rise_gain >= 6.0 && t - last_boost > 0.6) gl_rumble_pulse(0.8f, 0.15f, 0.45f, 0.4f, 4), last_boost = t, ++boosts;
    } else {
        rise_start = -1;
    }
    if (!jump && acc < -45.0 && last_v + (float)(-acc * dt) > 8.0f && g_hu_brake < 0.5f && t - last_hit > 0.3) gl_rumble_pulse(1.0f, 0.05f, 0.3f, 0.9f, 5), last_hit = t, ++hits;
    eng_sum += eng, ++n, rise_max = std::max(rise_max, acc), fall_max = std::min(fall_max, acc);
    if (t - t_log > 10.0) {
        if (t_log > 0 && n > 0) {
            char b[200];
            std::snprintf(b, sizeof b, "[rumble] 10 s: %d boosts, %d hits, engine mean %.2f%s, largest rise %.0f / fall %.0f m/s per s\n", boosts, hits,
                          eng_sum / n, pad ? "" : " (no controller: off)", rise_max, fall_max);
            host_log(b);
        }
        t_log = t, boosts = hits = n = 0, eng_sum = rise_max = fall_max = 0;
    }
}
void startlap_arm_on_go(CPUState* c, uint32_t racer);
// (the player's racer, for the start-lap GO check in racer_update - owner, 2026-12-15: "it stayed lap 1": with QUICK RACE AI the racer is
// handed to the AI at the start, the human controller's update stops before GO, and the check here never fired)
std::atomic<uint32_t> g_startlap_racer{0};
void human_update_controls(CPUState* c) {
    gl_note_player_driving();
    const uint32_t racer = ld32(c->r[0] + 0x28);
    if (racer) g_startlap_racer = racer;
    if (racer) startlap_arm_on_go(c, racer);
    trailer::before_human_controls(c, racer);
    if (racer) autorace_player(c, racer);
    if (racer) quick_race_ai_player(c, racer);
    if (racer) vehicle_check(c, racer);
    const uint32_t type = racer ? ld32(racer + 0x9d88) : 9;
    g_hu_racer = racer && type <= 1 ? racer : 0;
    g_hu_on = gl_steer_touch_active();
    g_hu_brake = g_hu_drift = g_hu_sent_b = g_hu_sent_d = 0.0f;
    g_in_human_controls = true;
    g_rumble_racer = racer, g_rumble_throttle = 0.0f;
    fn_004830b0_orig(c);
    g_in_human_controls = false;
    trailer::after_human_controls(c, racer);
    if (racer) driving_rumble(c, racer);
    if (!g_hu_racer) return;
    if (gl_gamepad_connected()) {
        g_pad_brk_max = std::max(g_pad_brk_max, g_hu_brake), g_pad_drf_max = std::max(g_pad_drf_max, g_hu_drift);
        static auto pt = std::chrono::steady_clock::now();
        static int plogged = 0;
        const auto pn = std::chrono::steady_clock::now();
        if (std::chrono::duration<double>(pn - pt).count() > 2.0) {
            if (plogged++ < 150) {
                char b[160];
                std::snprintf(b, sizeof b, "[pad] 2 s driving: throttle max %.2f, brake max %.2f, drift max %.2f\n", g_pad_acc_max, g_pad_brk_max, g_pad_drf_max);
                host_log(b);
            }
            g_pad_acc_max = g_pad_brk_max = g_pad_drf_max = 0.0f, pt = pn;
        }
    }
    static bool was = false;
    static int logged = 0, wait = -1;
    static std::string line;
    static uint32_t frames = 0;
    ++frames;
    const bool down = g_hu_brake > 0.5f || g_hu_drift > 0.5f;
    if (down && !was && logged < 80) {
        char b[200];
        std::snprintf(b, sizeof b, "[drift] press (%s, stick %s): brake %.2f drift %.2f -> passed on brake %.2f drift %.2f; state %u",
                      type == 0 ? "car" : "boat", g_hu_on ? "touched" : "free", g_hu_brake, g_hu_drift, g_hu_sent_b, g_hu_sent_d,
                      drift_state(racer, type));
        line = b, wait = 0, frames = 0, ++logged;
    }
    was = down;
    if (wait >= 0) {
        if (frames == 1 || frames == 5 || frames == 15) line += ", +" + std::to_string(frames) + " " + std::to_string(drift_state(racer, type)) + (down ? "" : " (released)");
        if (frames >= 15) host_log(line + "\n"), wait = -1;
    }
}
// The race notification sound (Play_SM_BubbleMessage_Pop, Wwise id 0xaaa5b648) repeats through whole races, with
// or without its banner showing (owner, 2026-11-09, Shinobi recording). Diagnostics: every post of it is logged with
// the guest return addresses of the Sumo wrapper and the low-level call (csv address = guest - 0x10000), at most 400
// lines; every 20 s in a race the most-posted event ids.
constexpr uint32_t kBubblePop = 0xaaa5b648;
std::mutex g_sfx_mu;
std::map<uint32_t, uint32_t> g_sfx_counts;
int64_t g_sfx_last_dump = 0;
uint32_t sfx_wrapper_lr();
void sfx_note(uint32_t id, uint32_t lr, const char* via) {
    const int64_t t = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::lock_guard<std::mutex> lk(g_sfx_mu);
    ++g_sfx_counts[id];
    static int logged = 0;
    if (id == kBubblePop && logged < 400) {
        ++logged;
        char b[200];
        std::snprintf(b, sizeof b, "[sfx] bubble pop via %s, caller %08x (csv %08x), wrapper caller %08x, t %lld ms, %u so far\n",
                      via, lr, lr - 0x10000, sfx_wrapper_lr(), (long long)t, g_sfx_counts[id]);
        host_log(b);
    }
    if (t - g_sfx_last_dump >= 20000) {
        g_sfx_last_dump = t;
        std::vector<std::pair<uint32_t, uint32_t>> v;
        for (auto& kv : g_sfx_counts) v.push_back({kv.second, kv.first});
        std::sort(v.rbegin(), v.rend());
        std::string line = "[sfx] most posted:";
        for (size_t i = 0; i < v.size() && i < 10; ++i) {
            char b[32];
            std::snprintf(b, sizeof b, " %08x x%u", v[i].second, v[i].first);
            line += b;
        }
        host_log(line + "\n");
    }
}
// SlAudio_Wwise::PostEvent (both, static: no 'this'): only their return address is kept (thread-local) for the
// AK::SoundEngine::PostEvent call they make; no argument is read (an early version read r1 as the name and crashed)
thread_local uint32_t t_sfx_wrapper_lr = 0;
void sl_post_event_name(CPUState* c) {
    const uint32_t was = t_sfx_wrapper_lr;
    t_sfx_wrapper_lr = c->r[14];
    fn_006aeaf0_orig(c);
    t_sfx_wrapper_lr = was;
}
void sl_post_event_id(CPUState* c) {
    const uint32_t was = t_sfx_wrapper_lr;
    t_sfx_wrapper_lr = c->r[14];
    fn_006aeb44_orig(c);
    t_sfx_wrapper_lr = was;
}
uint32_t sfx_wrapper_lr() { return t_sfx_wrapper_lr; }
void ak_post_event(CPUState* c) {  // AK::SoundEngine::PostEvent(unsigned id, ...): r0 = id
    sfx_note(c->r[0], c->r[14], "AK");
    fn_007af958_orig(c);
}
void ak_post_event_ext(CPUState* c) {
    sfx_note(c->r[0], c->r[14], "AK ext");
    fn_007afb08_orig(c);
}
// HUD::HUDObject_ScoringMoveText::QueueString(this, const char* text, float): the race notification text; its sound
// (Play_Global_Message_Alert, posted when each queued text starts) came 172 times in one Shinobi race (log 1109_sfx).
// Logged: the text, the time, and code addresses found in the guest stack (a rough backtrace), 600 lines at most.
void scoring_queue_string(CPUState* c) {
    static int logged = 0;
    if (logged < 600) {
        ++logged;
        std::string text = "(none)";
        if (c->r[1] && g_threads_mem && g_threads_mem->is_mapped(c->r[1], 1)) {
            text.clear();
            for (uint32_t k = 0; k < 64 && g_threads_mem->is_mapped(c->r[1] + k, 1); ++k) {
                const char ch = (char)ld8(c->r[1] + k);
                if (!ch) break;
                text += (ch >= 32 && ch < 127) ? ch : '?';
            }
        }
        std::string back;
        const uint32_t sp = c->r[13];
        int found = 0;
        for (uint32_t k = 0; k < 96 && found < 8 && g_threads_mem && g_threads_mem->is_mapped(sp + 4 * k, 4); ++k) {
            const uint32_t w = ld32(sp + 4 * k);
            if (w >= 0x310000 && w < 0x880000) {
                char b[16];
                std::snprintf(b, sizeof b, " %06x", w - 0x10000);
                back += b, ++found;
            }
        }
        const int64_t t = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        char b[200];
        std::snprintf(b, sizeof b, "[sfx] notification text \"%s\" (%.2f), t %lld ms, lr %06x, stack (csv)", text.c_str(),
                      (double)[&] { float f; std::memcpy(&f, &c->r[2], 4); return f; }(), (long long)t, c->r[14] - 0x10000);
        host_log(std::string(b) + back + "\n");
    }
    // HUD::HUDManager::HandleMessage (csv 0x5189a4) hands each scoring message to the player's HUD instance, to the one in
    // slot 0x24 (player 0 only) and to the one in slot 0x3c: each has its own text queue and plays the alert sound when
    // its copy starts, three sounds per message, the later copies delayed by their own queues (owner, 2026-11-09: still
    // some misfires; log 1109_sfx2: 25 messages, 75 queued texts, 150 alert sounds). Only the first copy (the player's
    // own instance) is queued: the same text from another object within 100 ms is dropped.
    static uint32_t last_obj = 0;
    static std::string last_text;
    static int64_t last_t = 0;
    std::string text;
    for (uint32_t k = 0; c->r[1] && k < 64 && g_threads_mem && g_threads_mem->is_mapped(c->r[1] + k, 1); ++k) {
        const char ch = (char)ld8(c->r[1] + k);
        if (!ch) break;
        text += ch;
    }
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (!text.empty() && text == last_text && c->r[0] != last_obj && now - last_t < 100) {
        static int dropped = 0;
        if (dropped++ < 200) host_log("[sfx] notification copy dropped (another HUD instance): \"" + text + "\"\n");
        c->r[15] = c->r[14];  // return to the caller (the lifted caller checks pc == its return address)
        return;
    }
    last_obj = c->r[0], last_text = text, last_t = now;
    fn_005443bc_orig(c);
}
// The start boost's wheel effect only from GO (owner, 2026-12-15: "it doesnt make sense if tires arent moving and the smoke doesnt even
// animate. Show it only from GO"): the racer's start boost level (+0xb40c) is read only by GameEffectBoost::Vehicle::Update (the swirl /
// smoke at the wheels), Racer::OnNetMessage_StartBoostLevel and Racer::InitialiseRacerServices; the boost at GO is requested by
// BoostStart::OnExit from the boost start's own level (this +0x18). Held at 0 through the countdown (after each BoostStart::Update).
std::atomic<uint64_t> g_countdown_until{0};
  // (boost_start_update: the countdown runs while BoostStart::Update does)
// [startchk] checker (owner, 2026-12-17: "whats with the back and forth on trim?" - the grey / white kart trim follows the Quick Race's
// borrowed World Tour event (white: RoadRace_1 / BoostChallenge_2, grey: SingleRace_2 / AirRace_2 / DLC1_BattleRace_1), every one a 3-lap
// race): once per countdown, the player's kart position and the GI volume's enclosure there (how open to the sky its spot is)
void start_check(uint32_t racer) {
    static uint64_t last = 0;  // (the player's last countdown frame seen: one line per countdown)
    if (!racer) return;
    const uint32_t kind = ld32(racer + 0xa4a8);
    if (kind == 7 || kind == 9) return;  // (CPU racers)
    const uint64_t now = gl_frame_count();
    const bool fresh = last == 0 || now > last + 600;
    last = now;
    if (!fresh) return;
    const auto fl = [](uint32_t a) { float x; uint32_t u = ld32(a); std::memcpy(&x, &u, 4); return x; };
    const uint32_t vt = ld32(racer + 0x9d88);
    const uint32_t body = vt == 1 ? ld32(racer + 0x27c8) : vt == 2 ? ld32(racer + 0x4f18) : ld32(racer + 0x78);
    if (!body) { last = 0; return; }  // (try again next frame)
    const float p[3] = {fl(body + 0xc0), fl(body + 0xc4), fl(body + 0xc8)};
    char b[200];
    std::snprintf(b, sizeof b, "[startchk] player kart at %.1f %.1f %.1f (drive mode %u), GI enclosure there %.2f\n", p[0], p[1], p[2], vt,
                  gl_gi_enclosure_at(p[0], p[1] + 1.5f, p[2]));
    host_log(b);
}
void boost_start_update(CPUState* c) {
    const uint32_t racer = ld32(c->r[0]);
    fn_004552e4_orig(c);
    if (racer) st32(racer + 0xb40c, 0);
    g_countdown_until = gl_frame_count() + 2;
    start_check(racer);
}
void boost_start_exit(CPUState* c) {
    const uint32_t racer = ld32(c->r[0]);
    fn_004554c4_orig(c);
    if (racer) st32(racer + 0xb40c, 0);
    g_countdown_until = 0;
}
// ... and the tyre smoke the game starts at the standing wheels (owner, 2026-12-17: "the static smoke is back in my tire" - driving himself
// now (QUICK RACE AI off), revving in the countdown; tap 13325: a 12-quad particle draw, prog 99, the stock 32 x 32 puff ec4af2b2, over the
// front wheel at GET READY): GameEffectCarTyreSmoke::Start held off until GO, as the start boost's. '[tyresmoke]' logs the calls (checker)
void tyre_smoke_start(CPUState* c) {
    const bool countdown = gl_frame_count() <= g_countdown_until.load();
    static int logged = 0;
    if (logged < 12) {
        ++logged;
        host_log(std::string("[tyresmoke] Start at frame ") + std::to_string(gl_frame_count()) + (countdown ? " - countdown: held off" : " - racing") + "\n");
    }
    if (countdown) { c->r[15] = c->r[14]; return; }
    fn_005365fc_orig(c);
}

// The Vita's HDR skies (engine format 13, half-float) showed as blocks one texel wide, about 10 screen pixels: banded, low-res
// (owner, 2026-11-03, there since the Vita's skies came over). SlTexture_Platform::ShouldFormatForceToNearest answers yes for
// float formats unless its extension flag is set. The GPU filters them (GL_OES_texture_half_float_linear, _float_linear).
void no_forced_nearest(CPUState* c) {
    fn_00365b68_orig(c);
    c->r[0] = 0;
}

// Item capsules keep their glass at a distance (owner, 2026-11-03). SlModelLibrary::TestVisibility (0x6d0728) culls a model under
// g_pixelCull (12) pixels on its 1024-based size estimate, unless g_disablePixelCull is set; in the transparent pass that took
// the capsule's glass at ~50 units, popping back in as the car came close (captures 3729-3866; the opaque pass kept the body).
// The flag is set around capsules only: the cull spares the rest of the scene real draws. Capsule models by their block's word
// 0 (far and near, red and special).
constexpr uint32_t kDisablePixelCull = 0xa73910;
constexpr uint32_t kDvVegetationModel = 0xf4169a39;
void capsule_render_instances(CPUState* c) {
    const uint32_t block = ld32(c->r[0] + 0xc), id = block ? ld32(block) : 0;
    if (id != 0xc4f33c5a && id != 0x663023dd && id != 0xfdfc9ab0 && id != 0x7896702f) {
        fn_006d157c_orig(c);
        return;
    }
    const uint8_t was = ld8(kDisablePixelCull);
    st8(kDisablePixelCull, 1);
    fn_006d157c_orig(c);
    st8(kDisablePixelCull, was);
}

constexpr uint32_t kVegetationModel = 0x5ba5ee50;  // se_entity_afterburn_bakeddefinition_vegetation.model
// (Dream Valley's trees: the Vita's bake has another name there, vegetation:se_entity_bakeddefinition_trees.model - the PC's plants under its hash)
bool pc_veg_model(uint32_t hash) { return hash == kVegetationModel || hash == kDvVegetationModel; }
std::atomic<bool> g_mobile_vegetation{false};
void select_lod(CPUState* c) {
    uint32_t w = c->r[2];
    const uint32_t model = c->r[0];  // (r0 before the game's code: it returns with another value - the [lod] lines printed 2)
    uint32_t cmd = ld32(w + 0xd0), n = ld32(w + 0xe4), arr = ld32(w + 0xe8);
    uint32_t off = ld16(cmd + 4), cnt = ld16(cmd + 6);
    // (all instances: the first 64 until 2026-11-22 - owner: Ocean View's PC palms "pop in/out while driving", groups of up to
    // 298 instances, the rest switched LOD and dropped out past the farthest range)
    const uint32_t m = std::min<uint32_t>(n, 4096);
    static thread_local std::vector<uint8_t> pending;
    pending.assign(m, 0);
    for (uint32_t i = 0; i < m; ++i) {
        uint32_t inst = arr + 0x120 * i;
        pending[i] = ld16(inst + 0x88) != 1 && ld8(inst + 0x84 + off) == 0xff;
    }
    // the vegetation bake: an instance the game left without a LOD (past the farthest range) but in view is drawn at that LOD
    const bool veg = g_mobile_vegetation.load() && model && ld32(model) == kVegetationModel;
    fn_006d0204_orig(c);
    if (cnt < 1 || cnt > 16 || (cnt < 2 && !veg))  // (the vegetation's single-LOD commands too: their range ends as well)
        return;
    uint32_t best = 0;
    float best_max = -1e30f;
    for (uint32_t k = 0; k < cnt; ++k) {
        uint32_t mx = ld32(cmd + 0x10 + 12 * k);
        float f;
        std::memcpy(&f, &mx, 4);
        if (f > best_max) best_max = f, best = ld32(cmd + 0x14 + 12 * k);
    }
    static uint64_t veg_kept = 0, veg_calls = 0;
    for (uint32_t i = 0; i < m; ++i) {
        uint32_t at = arr + 0x120 * i + 0x84 + off;
        if (!pending[i])
            continue;
        if (ld8(at) == 0xff) {
            if (veg) st8(at, best), ++veg_kept;
            continue;
        }
        if (veg)  // the game's own choice for plants in range (owner, 2026-11-22: "palm leave also not shaded" once every
            continue;  // instance was forced to the farthest-range LOD)
        static int logged = 0;
        if (ld8(at) != (best & 0xff) && logged < 24) {
            ++logged;
            uint32_t sc = ld32(w + 0xc0);
            float scale;
            std::memcpy(&scale, &sc, 4);
            char b[200];
            std::snprintf(b, sizeof b, "[lod] model %08x scale %g: chose %u, drawing %u (of %u)\n", model ? ld32(model) : 0, scale, ld8(at), best & 0xff, cnt);
            host_log(b);
        }
        st8(at, best);
    }
    if (veg && ++veg_calls % 3000 == 0) {  // checker
        char b[120];
        std::snprintf(b, sizeof b, "[lod] vegetation, last 3000 LOD commands: %llu plants past the farthest range kept\n", (unsigned long long)veg_kept);
        host_log(b);
        veg_kept = 0;
    }
}

// SAART+ diagnostic (character select: a new racer's first tap starts the race). Log only; the original runs unchanged.
// ciOSMenuHelper::TouchMenu_AreaReleased(area): tile = this[0x18 + 4 area]; two-tap mode this[0x824]; selected
// tile this[0x898]; per-tile flags byte this[0x48 + 0x14 tile] (bit 1, bit 3 = confirm allowed); confirm -> this[0x89c].
int g_select_logs = 0;
void select_log(const char* s) {
    if (g_select_logs++ < 200) host_log(s);
}
void menu_area_released(CPUState* c) {
    uint32_t self = c->r[0], area = c->r[1];
    uint32_t tile = ld32(self + 0x18 + 4 * area);
    char buf[240];
    std::snprintf(buf, sizeof buf, "[select] menu tap area %u tile %d selected %d two-tap %u blocked %u flags %02x | before 890=%d 89c=%d 8a0=%d\n",
                  area, (int)tile, (int)ld32(self + 0x898), ld8(self + 0x824), ld8(self + 0x823),
                  (int)tile >= 0 && tile < 200 ? ld8(self + 0x48 + 0x14 * tile) : 0xff, (int)ld32(self + 0x890),
                  (int)ld32(self + 0x89c), (int)ld32(self + 0x8a0));
    select_log(buf);
    fn_00490658_orig(c);
    std::snprintf(buf, sizeof buf, "[select]   after selected %d 890=%d 89c=%d 8a0=%d\n", (int)ld32(self + 0x898),
                  (int)ld32(self + 0x890), (int)ld32(self + 0x89c), (int)ld32(self + 0x8a0));
    select_log(buf);
}
// ciOSCharacterSelect::ResetTouchForAds (ELF 0x489490): the character select's "GET FREE RINGS?" ad button is a state
// machine at this+0xaa0 run by ciOSCharacterSelect::Update (ELF 0x4af9c8): state 0 waits 5 s, then animates the button
// in (object 0x4de8b2b4) and SetTouchRegionForAds registers its touch areas (0x29a in state 0, 0x299 in state 2).
// Owner, 2026-10-24: remove the button. State 5 is outside Update's switch (0..4) and SetTouchRegionForAds registers
// nothing for it, so the button never appears and has no touch area. Set before the original, which then only removes
// the areas.
constexpr uint32_t kCharSelectAdState = 0xaa0;
constexpr uint32_t kAdStateOff = 5;
void charselect_reset_ads(CPUState* c) {
    st32(c->r[0] + kCharSelectAdState, kAdStateOff);
    fn_00499490_orig(c);
}

// Front-end scene objects hidden every frame with the game's own SceneManager::HideObject(hash, hide) (ELF 0x74bc48;
// it looks the object up in the global ObjectManager, so `this` is not used). Parking the ad state machine alone
// froze the "GET FREE RINGS?" panel open (owner's capture, 2026-10-24), and blanking the Google+ button's keyframes
// (UI_HIDDEN) did not hide it either.
constexpr uint32_t kSceneHideObject = 0x0075bc48;
constexpr uint32_t kFreeRingsPanel = 0x4de8b2b4;   // the character select's ad panel (ring "FREE" tab / "GET FREE RINGS?")
constexpr uint32_t kGooglePlayButton = 0xdae5466e; // the main menu's Google+ SIGN IN button (cAndroidGooglePlayHelper)
bool hide_scene_object(CPUState* c, uint32_t hash, const char* what) {
    uint32_t found = guest_invoke(c, kSceneHideObject, {0, hash, 1});
    static std::map<uint32_t, bool> logged;
    if (found && !logged[hash]) {
        logged[hash] = true;
        char b[96];
        std::snprintf(b, sizeof b, "[ui] hidden: %s\n", what);
        host_log(b);
    }
    return found != 0;
}

// ciOSCharacterSelect::Update (ELF 0x4af9c8): the ad state machine stays parked (no animation, no touch areas; the
// first time, SetTouchRegionForAds(this, false), guest 0x499410, removes any area already added) and the panel is
// hidden.
constexpr uint32_t kSetTouchRegionForAds = 0x00499410;  // ciOSCharacterSelect::SetTouchRegionForAds
// Locked characters on the character select (owner, 2026-10-24): the shown racer and its vehicle are drawn black
// (gles_host.cpp, while charselect_silhouette_frame() is recent) and the name panel reads "???". "Locked" is the
// tile lock icon's condition: EconomyInfo Locked (+0xc) and not IsPurchasedOrLoanedOnline.
constexpr uint32_t kEconImage = 0x34, kEconLocked = 0xc;
constexpr uint32_t kIsPurchasedOrLoaned = 0x00499780;  // ciOSCharacterSelect::IsPurchasedOrLoanedOnline(EconomyInfo*)
constexpr uint32_t kCharSelectEconomy = 0x8ec;
std::atomic<bool> g_charselect_locked_shown{false};    // the racer model on screen is a locked character's
std::atomic<bool> g_charselect_locked_selected{false}; // the selected character is locked (its model may still load)
std::atomic<uint64_t> g_charselect_silhouette_frame{0};
// The racers sold for stars alone - AGES and the custom characters. They are never Locked (a Locked one cannot be bought), so
// until bought they count as locked by name (owner, 2026-12-26: AGES raced unbought; "AGES is not a black silhouette").
bool star_racer(uint32_t item) {
    static const char* const kStarRacers[] = {"segabot", "rou", "cre", "jet", "wav", "sto", "vec", "sil", "bla", "esp"};
    for (const char* n : kStarRacers)
        if (item == sumohash(n)) return true;
    return false;
}
bool charselect_is_locked(CPUState* c, uint32_t self, uint32_t eco) {
    return eco && (ld8(eco + kEconLocked) || star_racer(ld32(eco + 4))) && !guest_invoke(c, kIsPurchasedOrLoaned, {self, eco});
}
void charselect_mark_frame() {
    if (g_charselect_locked_shown) g_charselect_silhouette_frame = gl_frame_count();
}

// ciOSCharacterSelect::ShowCharacterDetails(index) (ELF 0x4af1bc; from TriggerSelectedCharChange whenever the shown
// character changes): stats + name panel (ChangeTextObjectString(0x92443be5, the slot's name generator at
// this+0x978)). A locked character's name is replaced with "???" (our text key, settings_screen.cpp runtime_text).
// name panel text object (a scene object hash, not code)
constexpr uint32_t kCharNameText = 0x92443be5;
uint32_t g_charselect_index = 0, g_charselect_tiles = 0, g_charselect_tile_count = 0;  // shown character; the tiles' helper (0: no silhouette in it)
void charselect_show_details(CPUState* c) {
    uint32_t self = c->r[0], idx = c->r[1];
    fn_004bf1bc_orig(c);
    uint32_t eco = idx < 35 ? ld32(self + kCharSelectEconomy + 4 * idx) : 0;
    bool locked = charselect_is_locked(c, self, eco);
    g_charselect_index = idx;
    g_charselect_locked_selected = locked;  // the model takes it when it has loaded (charselect_character_loaded)
    if (locked)
        guest_invoke(c, kChangeTextKey, {guest_invoke(c, kGetSceneManager, {}), kCharNameText, runtime_text("???")});
}

// cCharacterLoader::SetupCharacterWhenLoaded (ELF 0x4ab2a8): the newly selected character's model has loaded and
// replaces the one on screen. The silhouette follows the model, not the selection: switching from a locked to an
// unlocked character cleared it at once while the locked model was still shown, for about a second (owner,
// 2026-10-24); the other way round the unlocked model went black before the locked one appeared.
void charselect_character_loaded(CPUState* c) {
    fn_004bb2a8_orig(c);
    g_charselect_locked_shown = g_charselect_locked_selected.load();
    charselect_mark_frame();
}

uint32_t locked_tile(uint32_t image) {
    char name[48];
    std::snprintf(name, sizeof name, "saartplus_render_tile_locked_%08x", image);
    return sumohash(name);
}
void charselect_show_details_now(CPUState* c, uint32_t self, uint32_t idx) { guest_invoke(c, 0x004bf1bc, {self, idx}); }
// Bought on this very screen (for stars): the tile, the racer and the name come out at once.
constexpr uint32_t kForceUpdateItems = 0x004a00d4;  // ciOSMenuHelper::ForceUpdateItems()
constexpr uint32_t kTileImages = 0x3c, kTileSize = 0x14;
void charselect_reveal_bought(CPUState* c, uint32_t self) {
    if (!g_charselect_tiles) return;
    int shown = 0, left = 0;
    for (uint32_t i = 0; i < g_charselect_tile_count; ++i) {
        const uint32_t eco = ld32(self + kCharSelectEconomy + 4 * i), tile = g_charselect_tiles + kTileImages + kTileSize * i;
        if (!eco) break;
        if (ld32(tile) != locked_tile(ld32(eco + kEconImage))) continue;
        if (charselect_is_locked(c, self, eco)) { ++left; continue; }
        st32(tile, ld32(eco + kEconImage));
        ++shown;
        if (i == g_charselect_index) {
            charselect_show_details_now(c, self, i);
            g_charselect_locked_shown = false;
            g_charselect_silhouette_frame = 0;
        }
    }
    if (shown) {
        guest_invoke(c, kForceUpdateItems, {g_charselect_tiles});
        host_log("[charselect] bought: " + std::to_string(shown) + " silhouette(s) revealed\n");
    }
    if (!left) g_charselect_tiles = 0;
}

void charselect_update(CPUState* c) {
    uint32_t self = c->r[0];
    mobile_tour_character_select();
    if (ld32(self + kCharSelectAdState) != kAdStateOff) {
        st32(self + kCharSelectAdState, kAdStateOff);
        guest_invoke(c, kSetTouchRegionForAds, {self, 0});
    }
    fn_004bf9c8_orig(c);
    mobile_tour_character_select_ryo(c);
    hide_scene_object(c, kFreeRingsPanel, "free-rings panel (character select)");
    charselect_reveal_bought(c, self);
    charselect_mark_frame();
}

// ciOSCharacterSelect::PreUpdate (ELF 0x4b8a20): the screen's loading phase (until the first racer has loaded) runs
// this instead of Update (state at this+8: 0 load resources, 1-2 wait, 3 create + show the scene, 4 wait for the
// intro, then NextState). State 3 itself plays the panel's intro (anim 0xf7aac1ed on 0x4de8b2b4) and hides the panel
// again only when the byte at this+0xb5c is set: the game's no-ads flag, which state 0 computes as (global mode
// [+0x124] is 5 or 6). With it set, Update also skips the ad state machine and ResetTouchForAds adds no ad touch
// areas. Hiding the panel from here after the call was not enough: it still showed during loading (owner, 2026-10-24;
// log: HideObject found it only when state 4 ended). So the flag is forced on around every call; if state 0's write
// and state 3 ran in one call, the panel is hidden right after. Each state is logged once ([charselect]).
// Ryo (dragon) as the player has him (owner, 2026-11-26: after the ARCADE CUP he stayed black; then bought, upgrades
// bought, backed out: "locked again and it was asking me to repurchase him"; then locked again after a race - the tile
// showed his 6000 price). Mobile's weekly-challenge Ryo, in three places:
// - ciOSCharacterSelect::PreUpdate (ELF 0x4b8f2c) takes dragon's EconomyInfo (GetEconomyInfoByHash(0x19a04d1f), ELF
//   0x4b8f30) and on every visit rewrites it from TakeDragonSnapshot (the weekly streak and clock): purchased (+9) 1 /
//   Locked (+0xc) 0, or 0 / 1 - over the cup unlock and the ring purchase; the tiles' prices are made from it right
//   after. That lookup answers 0 for that one call: the code then skips the rewrite (`beq` past it).
// - cProgressUnlockHelpers::CanAffordRetry (ELF 0x4e1250): racing as dragon, no retry unless TakeDragonSnapshot. It now
//   answers whether Ryo is bought.
// - cASNProfile::OnSave2 (ELF 0x4710c8) leaves dragon out of the saved economy flags, so his purchase never reached
//   the save: kept in our own file (mobile_tour.cpp ryo_save / ryo_load, at the profile's save / load).
constexpr uint32_t kDragonHash = 0x19a04d1f;         // sumohash("dragon"), the literal at ELF 0x4b93ec
constexpr uint32_t kRyoRewriteReturn = 0x004c8f34;   // return address of PreUpdate's lookup (ELF 0x4b8f34)
constexpr uint32_t kEconomyByHashChar = 0x00492c2c;  // FeGameDatabaseHelpers::GetCharactersEconomyInfo(unsigned)
void economy_info_by_hash(CPUState* c) {
    if (c->r[14] == kRyoRewriteReturn && c->r[0] == kDragonHash) {
        static int logged = 0;
        if (logged++ < 3) host_log("[charselect] weekly-challenge rewrite of Ryo skipped\n");
        c->r[0] = 0;
        c->r[15] = c->r[14];
        return;
    }
    fn_004bfff4_orig(c);
}
void take_dragon_snapshot(CPUState* c) {
    const uint32_t lr = c->r[14];
    const uint32_t eco = guest_invoke(c, kEconomyByHashChar, {kDragonHash});
    c->r[0] = eco && ld8(eco + 9) ? 1 : 0;
    c->r[15] = lr;
}
constexpr uint32_t kCharSelectState = 0x8;
constexpr uint32_t kCharSelectNoAds = 0xb5c;
uint32_t g_charselect_building = 0;  // the character select whose PreUpdate is running (for charselect_setup_tiles)
// Mac bench only (SAART_NEWGAME, filming): the character select as on a new save - only Sonic bought, the racers that Economy.dat
// starts Locked (0x461c28dc) locked again, 0 rings and stars. In memory, on the bench's own copy of a save.
constexpr uint32_t kBenchProfile = 0x00a46fec;  // g_ASNProfile
void bench_new_game(CPUState* c) {
    static const bool on = std::getenv("SAART_NEWGAME") != nullptr;
    if (!on) return;
    static const char* const kOpen[] = {"tails", "knuckles", "amy", "aiai", "meemee", "beat", "bdjoe", "ulala", "alexkidd", "segabot",
                                        "rou", "cre", "vec", "sil", "bla", "esp"};
    static const char* const kLocked[] = {"gum", "dragon", "pudding", "amigo", "nights", "reala", "joemusashi", "vyse", "gilius",
                                          "wreckitralph", "shadow", "metalsonic", "eggman"};
    int n = 0;
    auto reset = [&](const char* name, uint8_t locked) {
        const uint32_t eco = guest_invoke(c, kEconomyByHashChar, {sumohash(name)});
        if (!eco || ld32(eco + 4) != sumohash(name)) return host_log(std::string("[newgame] no shop entry: ") + name + "\n");
        st8(eco + 9, 0), st8(eco + 0xa, 0), st8(eco + kEconLocked, locked);
        ++n;
    };
    for (const char* k : kOpen) reset(k, 0);
    for (const char* k : kLocked) reset(k, 1);
    if (const uint32_t prof = ld32(kBenchProfile)) st32(prof + 0x670, 0xa1), st32(prof + 0x654, 0xc9);  // (GetRingsAvailable / GetStarsAvailable: 0)
    host_log("[newgame] " + std::to_string(n) + " racers reset\n");
}
void charselect_pre_update(CPUState* c) {
    uint32_t self = c->r[0];
    if (ld32(self + 8) == 0) bench_new_game(c);
    st32(self + kCharSelectAdState, kAdStateOff);
    st8(self + kCharSelectNoAds, 1);
    uint32_t before = ld32(self + kCharSelectState);
    if (before == 0) g_charselect_locked_shown = g_charselect_locked_selected = false, g_charselect_tiles = 0;  // a new visit: nothing shown yet
    g_charselect_building = self;
    fn_004c8a20_orig(c);
    g_charselect_building = 0;
    charselect_mark_frame();
    uint32_t after = ld32(self + kCharSelectState);
    bool rewritten = ld8(self + kCharSelectNoAds) == 0;
    st8(self + kCharSelectNoAds, 1);
    bool found = hide_scene_object(c, kFreeRingsPanel, "free-rings panel (character select)");
    static uint32_t logged_states = 0;
    if (after < 32 && !(logged_states & (1u << after))) {
        logged_states |= 1u << after;
        char b[160];
        std::snprintf(b, sizeof b, "[charselect] loading state %u -> %u: no-ads flag %s, free-rings panel %s\n", before,
                      after, rewritten ? "re-set (game wrote 0)" : "kept", found ? "hidden" : "not found");
        host_log(b);
    }
}

// ciOSMenuHelper::SetupTiles(names, images, scene hash, economy hashes) (ELF 0x48f7f0). The character select's
// PreUpdate (state 3) fills one slot per character: images at this+0x108 (EconomyInfo ItemImageHash, +0x34), economy
// pointers at this+0x8ec, then calls this and puts the lock icon on the slots whose character is not purchased and
// Locked (+0xc) (TileFlag::Lock). Owner, 2026-10-24: locked characters show a black silhouette of their render. The
// build adds one per tile (tools/render_art.py locked_tile_hash: sumohash("saartplus_render_tile_locked_<hash in
// hex>")); swapped here, so the economy rows keep the normal art and a character shows it as soon as it is
// unlocked. A slot is swapped only when its image is still its own economy row's (the slots line up). Slot count:
// the helper's +0x818 (set by TriggerSetup, SetupTiles' own loop bound), capped at the screen's 35 slots.
constexpr uint32_t kCharSelectImages = 0x108, kCharSelectSlots = 35;
constexpr uint32_t kMenuHelperTileCount = 0x818;
void charselect_setup_tiles(CPUState* c) {
    uint32_t self = g_charselect_building, images = c->r[2];
    if (self && images == self + kCharSelectImages) {
        int swapped = 0;
        uint32_t n = std::min(ld32(c->r[0] + kMenuHelperTileCount), kCharSelectSlots);
        for (uint32_t i = 0; i < n; ++i) {
            uint32_t eco = ld32(self + kCharSelectEconomy + 4 * i);
            if (!eco) break;
            uint32_t img = ld32(images + 4 * i);
            // (every locked tile logged with its entry, and Ryo's)
            const bool lk = charselect_is_locked(c, self, eco);
            if (lk || ld32(eco + 4) == sumohash("dragon")) {
                char t[160];
                std::snprintf(t, sizeof t, "[charselect] slot %u: entry %08x item %08x +8 %u locked %u bought/loaned %u image %s -> %s\n", i, eco,
                              ld32(eco + 4), ld8(eco + 8), ld8(eco + kEconLocked), (unsigned)!(!ld8(eco + kEconLocked) || lk), img == ld32(eco + kEconImage) ? "its own" : "other",
                              lk ? "locked" : "open");
                host_log(t);
            }
            if (img != ld32(eco + kEconImage) || !lk)
                continue;
            st32(images + 4 * i, locked_tile(img));
            ++swapped;
        }
        g_charselect_tiles = swapped ? c->r[0] : 0;
        g_charselect_tile_count = n;
        char b[96];
        std::snprintf(b, sizeof b, "[charselect] %d locked tiles shown as silhouettes\n", swapped);
        host_log(b);
    }
    fn_0049f7f0_orig(c);
}

// The All-Star (owner, 2026-10-24): on mobile it is bought in the race with stars (a HUD button, 1 star) and item boxes
// never give it to the player; the console gives it from item boxes to racers who are behind. Both halves are in the
// mobile code:
// - WeaponPodManager::GetNextWeaponForPlayer (ELF 0x414110, every item-box pick) asks CheckAwardAllStar (ELF 0x414024)
//   first. That returns 0 unless RaceHandler::m_eRaceType == 1, the racer type (Racer +0xa4a8) is 7 or 9, the award
//   cooldown (this +0xafc) has run out and the racer has its All-Star service; then RacerAllStarPower::
//   CheckAwardAllStar(factor) rolls the racer's award points (built up by UpdateAwardAllStar while behind, per track
//   segment, capped at 100), with factor = WeaponPodManager::m_Setup.AIAwardAllStarProbMod for types 7 / 9, else 1.0.
//   Types 7..9 are the non-local racers (Racer::IsLocalHumanPlayer: type - 7 > 2), so the 1.0 branch is dead code: the
//   player was cut out. Here the player takes that path again with factor 1.0 (the cooldown is set as for the AI).
// - The button: RacerAllStarPower::SetHudState (ELF 0x56b724) sends HUD message 0xaf with 4 = an All-Star in stock,
//   3 = can buy (AllowedToPurchase), 2 = single player without enough stars, 1 = multiplayer (no purchases). The
//   player's HUD always gets 1 now and AllowedToPurchase (ELF 0x56b668) is false.
constexpr uint32_t kRaceType = 0x00a63928;            // RaceHandler::m_eRaceType (ELF 0xa53928)
constexpr uint32_t kWeaponPodSetup = 0x009e1290;      // WeaponPodManager::m_Setup (ELF 0x9d1290): +8 award cooldown
constexpr uint32_t kGetService = 0x005ff6bc;          // ServiceList::GetService
constexpr uint32_t kRacerCheckAwardAllStar = 0x0057d5c0;  // AllStar::RacerAllStarPower::CheckAwardAllStar
constexpr uint32_t kRacerType = 0xa4a8, kRacerServices = 0xa4b0, kPodAwardCooldown = 0xafc;
constexpr uint32_t kServiceA = 0x936bfd9d, kServiceAllStar = 0xb2561018;  // service ids (CheckAwardAllStar's)
// The award alone gave the player nothing (owner, 2026-10-24: log "awarded", no item): GetNextWeaponForPlayer then
// only calls Racer::SendNetMessage_EnableAllStar, which does nothing outside network games, and the item itself comes
// from RacerAllStarPower::Enable (ELF 0x56bd60; reached from Racer::OnNetMessage_EnableAllStar): it puts weapon 0x15
// (the All-Star) into inventory slot 0 (RemoveWeapon 0 + AddWeapon 0x15, HUD message 0xb) and, for the local player,
// plays the announcer's shout 0x9df6926d - but returns at once when the racer is the local player (mobile's other
// cut). Enable is called here with the racer's type briefly 8 (not local), so the game's own code gives the item; the
// player fires it with the item button as on the console. The shout (the human-only tail) is played after.
constexpr uint32_t kAllStarStart = 0x0057be88;        // AllStar::RacerAllStarPower::Start
constexpr uint32_t kAllStarEnable = 0x0057bd60;       // AllStar::RacerAllStarPower::Enable
constexpr uint32_t kInventoryGetWeaponInSlot = 0x005485d0;  // Inventory::GetWeaponInSlot
constexpr uint32_t kPlayAnnouncerShout = 0x004387e4;  // Announcer::PlayAnnouncerShout
constexpr uint32_t kAllStarWeapon = 0x15, kAspInventory = 0x78, kAllStarShout = 0x9df6926d;
[[maybe_unused]] void give_player_allstar(CPUState* c, uint32_t racer, uint32_t asp) {
    uint32_t type = ld32(racer + kRacerType);
    st32(racer + kRacerType, 8);
    guest_invoke(c, kAllStarEnable, {asp});
    st32(racer + kRacerType, type);
    uint32_t inv = ld32(asp + kAspInventory);
    bool got = inv && guest_invoke(c, kInventoryGetWeaponInSlot, {inv, 0}) == kAllStarWeapon;
    if (got) guest_invoke(c, kPlayAnnouncerShout, {kAllStarShout, 1, 0, 0x7d0, 0});
    host_log(got ? "[allstar] item box: All-Star awarded to the player, in the item slot\n"
                 : "[allstar] item box: All-Star awarded, but Enable did not put it in the item slot\n");
}

// Second try (owner, 2026-10-24: "awarded, in the item slot" logged, yet only boosts / engines): after an award,
// GetNextWeaponForPlayer returns -1 and PickupBehaviour_WeaponPod::OnCollision (ELF 0x418870) stores that as the
// pod's item; the item roulette then fills the slot with an ordinary item over the All-Star that Enable had put
// there. Now the award only sets this flag, and the override of GetNextWeaponForPlayer (ELF 0x414110) returns weapon
// 0x15 (the All-Star; one of the item ids OnCollision handles) instead of -1, so the pod gives it through the
// ordinary item path. give_player_allstar (Enable) is kept but no longer used.
bool g_player_allstar_award = false;
void weaponpod_next_weapon(CPUState* c) {
    g_player_allstar_award = false;
    fn_00424110_orig(c);
    if (g_player_allstar_award) {
        g_player_allstar_award = false;
        c->r[0] = kAllStarWeapon;
        host_log("[allstar] item box: All-Star given to the player as the pod's item\n");
    }
}

// The All-Star in the item slot had no icon (owner, 2026-10-24): HUD::HUDObject_PowerUp::ChangeWeaponTexture(object,
// weapon) (ELF 0x533894) picks the icon from a jump table on the weapon id; 0x15 (never the player's on mobile) falls
// to the default (image 0xd013b903, blank) and returns 0. For 0x15 it now does what the known items do: stores the
// weapon at this+0x44 (unless object 7), HUD::SetNewTexture(this[+0xc], object, image) (ELF 0x52a6f0) with the HUD
// atlas's All-Star icon and returns object != 7.
// Icon (owner, 2026-10-25: not the one the old buy-with-a-star button turned into): 0xdc4f924e was Mod_AllStar.tga,
// the upgrade-mod picture. Now 0xacfe538e, the gold star medallion on the same iOSHUD_Elements page as the button's
// shopping-cart picture (0xcffaf7bc). The button (HUDObject_TabletAllStarButton) switches pictures through layout
// animations (ALLSTARBUYNOW_*, ALLSTARREADY_* labels, frames 490-517 / 436-459), and its run-time image names were
// not found in the binary, so the pick is by the atlas, pending the owner's check.
// The pufferfish's icon was picked first (image 0xacfe538e; owner, 2026-10-26); now the owner's gold star, added to the HUD
// atlas by the build as image 0x5a4a5753 (tools/saartplus_build.py allstar_icon).
constexpr uint32_t kHudSetNewTexture = 0x0053a6f0;
constexpr uint32_t kAllStarIcon = 0x5a4a5753;
void hud_change_weapon_texture(CPUState* c) {
    if (c->r[2] != kAllStarWeapon) {
        fn_00543894_orig(c);
        return;
    }
    uint32_t self = c->r[0], object = c->r[1];
    if (object != 7) st32(self + 0x44, c->r[2]);
    guest_invoke(c, kHudSetNewTexture, {ld32(self + 0xc), object, kAllStarIcon});
    c->r[0] = object != 7;
    c->r[15] = c->r[14];
}

// Boost start (owner, 2026-10-26): the console version gives a boost for revving with the countdown; mobile made it a
// shop item (BoostStart::DetermineAutoBoost ELF 0x444754: the local player's level = GetStartBoostLevelFromEconomy,
// the purchased start boosts clamped to 3, then BoostStart::OnExit requests BoostTypeDataStartLine level N and calls
// ConsumeStartBoosts), so the CPUs started faster. The player now gets level 3 (the top one) at every start, free.
// Both functions have no other callers.
// Grand Prix after the 4th race (owner, 2026-10-26: black screen at the end of a 4-race console cup; the log of
// that session was overwritten). GrandPrixTournament keeps m_Rounds[20] (0x114 each), m_NumRounds from the cup, place
// scores from the game definition: no 3-race limit found there. Diagnostics until the cause is known:
// - (the test shortcut that jumped a cup to its last round was removed on the owner's request, 2026-10-26; the end of
//   a cup ran fine with it); m_CurrentRound ELF 0xa558bc, m_NumRounds 0xa56e54
// - podium (cGrandPrixPodium) and back-from-game (ciOSBackFromGame) state changes (this +8) logged
// - a resource still loading after 600 checks is named (ResourceManager::IsLoading)
constexpr uint32_t kGpCurrentRound = 0x00a658bc, kGpNumRounds = 0x00a66e54;
void gp_tournament_init(CPUState* c) {
    trailer::remove_rivals(c->r[0]);  // (static: r0 the GameConfig)
    fn_006066d4_orig(c);
    char b[96];
    std::snprintf(b, sizeof b, "[gp] tournament: %u rounds\n", ld32(kGpNumRounds));
    host_log(b);
}
void log_state_change(const char* what, uint32_t self, uint32_t before) {
    uint32_t after = ld32(self + 8);
    if (after == before) return;
    char b[160];
    std::snprintf(b, sizeof b, "[gp] %s %08x: state %u -> %u (round %u of %u)\n", what, self, before, after,
                  ld32(kGpCurrentRound), ld32(kGpNumRounds));
    host_log(b);
}
void gp_podium_preupdate(CPUState* c) {
    uint32_t self = c->r[0], before = ld32(self + 8);
    fn_004b1fe4_orig(c);
    log_state_change("podium", self, before);
}
void back_from_game_preupdate(CPUState* c) {
    uint32_t self = c->r[0], before = ld32(self + 8);
    if (before == 0) {  // back in the menus: the last track's run-time lights and Vita tone map off (the character
        // select scene was lit by the track's lights near its origin: a white sheen, owner 2026-10-26)
        ssao::set_track("");
        gl_tonemap_set_track("");
    }
    fn_004ab238_orig(c);
    log_state_change("back from game", self, before);
}
void resource_is_loading(CPUState* c) {
    uint32_t str = c->r[1];
    fn_006217e4_orig(c);
    static std::string last;
    static uint32_t count = 0;
    if (!c->r[0]) return;
    std::string name;
    uint32_t p = str ? ld32(str) : 0, len = str ? ld32(str + 0xc) : 0;
    for (uint32_t i = 0; p && i < len && i < 200; ++i) name += (char)g_guest_mem[p + i];
    if (name != last) last = name, count = 0;
    if (++count == 600 || count == 6000) {
        host_log("[gp] still loading after " + std::to_string(count) + " checks: " + name + "\n");
        // every thread's backtrace (owner, 2026-10-27: results screen never loading, music cut out before it)
        if (count == 600) request_thread_dump(("stuck load: " + name).c_str());
    }
}

// Road pieces vanishing near the camera (owner, 2026-10-26: "whole pieces of road glow" on Shibuya / Afterburner;
// capture 23387's per-draw probe: the pixel under the kart keeps the sky's value - no road is drawn there). The
// model command lists' PVS / sector tests (SlModel::CmdTestVisibility*Pvs*, ELF 0x6c062c / 0x6c1148 / 0x6c0f54) look
// the camera's sector (work +0xdc, -1 = none) up in a per-model table (block + cmd +0x14) and skip the piece when its
// entry is 0. The converted tracks' sector data does not match the sector the game computes, so pieces near the
// camera were culled - a wrong guess (the glossy white finish was the track sun highlight): pvs_sector_culling is on by
// default again (the game's behaviour); off runs the tests with no sector (+0xdc = -1).
// ... and mobile's vegetation bake on a track that runs on the Vita's navigation (owner, 2026-11-19, Ocean View's new palms
// "randomly pop in and out - sometimes just the leaves, sometimes the stem, sometimes the whole tree"): its per-sector tables
// (tools/saartplus_build.py MOBILE_VEGETATION) are mobile's sector numbering, the camera's sector is the Vita track's - the
// tests of that model (SlModel this = r0, whose first word is the model hash) run with no sector there.
const char* const kMobileVegetationTracks[] = {"seasidehill2"};
// Tracks with the PC's vegetation bake under 5ba5ee50 (tools/saartplus_build.py TRACK_PC_MODELS / PC_VEGETATION): its plants
// are drawn with the lighting of the racers around the camera instead of the probe at the bake's origin (pc_vegetation_drawing)
const char* const kPcVegetationTracks[] = {"seasidehill2", "monkeyball", "billyhatcher", "burningrangers", "jetsetradio",
                                          "outrun", "panzerdragoon", "skiesofarcadia", "skysanctuary", "shinobi", "goldenaxe", "houseofthedead", "nights"};  // (skysanctuary out 2026-11-29, back 2026-12-21 with the PC's structures and sectors)
void note_mobile_vegetation_track(const char* folder) {
    {   // the game's pixel cull for every model on every track, 12 -> 4 ('pixels' of a 1024-wide screen; owner, 2026-12-01: boost
        // gates popping in only on entering a room, "boost rings ... pop in on some maps" - Burning Rangers' floor gate
        // (chevron_level2 / chevrons_scale2 at -243.8 7.3 60.8, placed at 0.35-0.5 scale) drawn again only 23 units away
        // ('[gate]'): under 12 'pixels' from further, more so with the wider FOV. The PC vegetation's own 3 stays (setup_instances_pvs)
        const float four = 4.0f;
        uint32_t b;
        std::memcpy(&b, &four, 4);
        const uint32_t was = ld32(0x0098fd50 + 0x10000);
        st32(0x0098fd50 + 0x10000, b);
        float w;
        std::memcpy(&w, &was, 4);
        host_log(std::string("[pvs] pixel cull ") + std::to_string(w).substr(0, 4) + " -> 4 (" + (folder ? folder : "?") + ")\n");
    }
    bool pcv = false;
    for (const char* t : kPcVegetationTracks) pcv = pcv || (folder && strcasecmp(folder, t) == 0);
    g_pc_vegetation = pcv;
    {
        float low = pcv || (folder && strcasecmp(folder, "allstarfinale") == 0) ? 0.03f : 0.0f;  // (0.05: Outrun Bay's palms gone at mid distance)
        if (folder && (strcasecmp(folder, "burningrangers") == 0 || strcasecmp(folder, "billyhatcher") == 0)) low = 0.0f;
        g_foliage_low = low;
        host_log(std::string("[pvs] FOLIAGE ") + (host_config().foliage < 0.5f ? "LOW" : "HIGH") + (low > 0 ? "" : " (no effect on this track)") + "\n");
    }
    // Billy Hatcher's cave crystals are in that bake (owner, 2026-11-28/29: "a lot of crystal pop in"): Ocean View's pixel cull
    // (3 instead of the game's 12) for its pieces there
    // ... and Burning Rangers' small wall pieces (owner, 2026-11-30: "mostly little vents or signs on the walls" popping in)
    // ... and Temple Trouble's (owner, 2026-11-30: "Temple trouble needs foliage fix")
    // Burning Rangers' PC environment bake (TRACK_PC_MODELS, under the Vita's hash b25adf2c; owner, 2026-12-01: "still saw some
    // light pop in", "some wall lights"): its small fixtures at pixel cull 1 - its area tables ruled out (the PC's and the Vita's
    // SlPvsData for the track are byte-identical: 505 volumes, same kd-tree)
    // (+ Ocean View's PC environment - owner, 2026-12-10, "a flickering waterfall on one of the outer islands": flicker recordings 4135 /
    // 4539 / 4956 - the island's rock (prog 500, 1128 indices) and its waterfall (503) in and out from frame to frame, the sky steady;
    // '[pvs] PC environment': 0 left out by the area tables, ~44 % culled out of view or too small - a far island at the size limit)
    g_pc_env_small_cull = folder && (strcasecmp(folder, "burningrangers") == 0 || strcasecmp(folder, "seasidehill2") == 0 ||
                                     strcasecmp(folder, "panzerdragoon") == 0);  // (+ Dragon Canyon, PC environment 2026-12-12)
    g_dc_track = folder && strcasecmp(folder, "panzerdragoon") == 0;
    g_pc_veg_small_cull = pcv && folder && (strcasecmp(folder, "billyhatcher") == 0 || strcasecmp(folder, "burningrangers") == 0 ||
                                            strcasecmp(folder, "monkeyball") == 0);
    {   // tracks drawn without the PVS sector lists (owner, 2026-11-24, Samba Studios: shadows popping in as sector borders are
        // crossed - a hangar's roof, the moon set 'in two pops': what a sector does not list is not drawn and casts nothing;
        // LIGHT DEBUG 18 fixed the roofs)
        bool np = false;
        for (const char* t : kNoPvsTracks) np = np || (folder && strcasecmp(folder, t) == 0);
        g_no_pvs_track = np;
        g_sb_pvs = folder && strcasecmp(folder, "classic_b") == 0;
        g_samba_hide = folder && strcasecmp(folder, "classic_d") == 0;
        if (np) host_log(std::string("[pvs] ") + folder + ": studio shell models drawn without the sector lists (their roofs' shadows)\n");
    }
    bool on = false;
    for (const char* t : kMobileVegetationTracks) on = on || (folder && strcasecmp(folder, t) == 0);
    g_mobile_vegetation = on;
    if (on) host_log(std::string("[pvs] ") + folder + ": mobile vegetation bake drawn without sector tests\n");
}
// ... and CmdSetupInstancesPvs (owner, 2026-11-20, the PC's Ocean View vegetation bake: "all plants seem to be missing"): it sets each
// instance's visibility mask (work +0xe8 instances of 0x120 bytes, +0xe4 count; mask at +0x80) from the per-sector tables, and
// the PC bake's CmdTestVisibilityNoSpherePvs (render command 12) culls an instance whose mask lacks the command's bits - with
// the Vita navigation's sector, the near plants were culled. On those tracks the vegetation model's instances are all visible.
// ... visible = the game's own per-instance test (owner, 2026-11-21: "a lot of obvious tree pop in, and trees seem to stay drawn
// outside of view"): CmdSetupInstancesPvs runs SlModelLibrary::TestVisibility (ELF 0x6c0728) on each instance and keeps the
// result at +0x88 (1 culled: outside the view or under the pixel cull; 2 partly, 3 wholly in view) - the masks set all on drew
// every plant of the track. The mask follows that result now, and the pixel cull (g_pixelCull, 12 'pixels' of a 1024-wide
// screen - ~30 of the phone's) is 3 for these instances. Only when the list is the instance array (work +0xd8): with none
// visible the game points it at the parent object.
int64_t g_veg_sector_min = 1 << 30, g_veg_sector_max = -1;
uint64_t g_veg_sector_off = 0, g_veg_no_sector = 0;
constexpr uint32_t kPixelCull = 0x0098fd50 + 0x10000;  // g_pixelCull (float)
// (owner, same day: "trees are flickering now but its whole trees": ~25 calls a frame, possibly on several job threads - the
// threshold swap was a race, one call putting 12 back while another still tested; and a mask from a single test could drop a
// tree for one frame.) The threshold now changes under a lock, back to the game's value when the last call leaves; and a plant
// seen in view stays drawn kVegHold frames after its test says culled. Checker: plants back in view within kVegHold frames
// of a cull (the flicker pattern), and overlapping calls.
constexpr uint64_t kVegHold = 10;
std::mutex g_veg_mu;
int g_veg_inside = 0;
uint32_t g_veg_pix = 0;
// keyed by the instance's source matrix in the bake (work +0xcc + its table's +0xc, + index x 64): the work array is a scratch
// buffer, reused by other groups in a frame (owner, 2026-11-21: still flickering; the first checker keyed by it: 10k "back in
// view" a log line)
struct VegSeen { uint64_t on = 0, cull = 0, tested = 0; uint8_t res = 0; };
std::unordered_map<uint32_t, VegSeen> g_veg_seen;
// FOLIAGE LOW (owner, 2026-12-27: a lighter setting for weaker devices; mobile's own plants are larger models and missing on 6 tracks): a plant
// piece of the PC vegetation bake is left out while its cull sphere's radius / its distance from the camera is under the track's figure. Judged per
// instance here, after the game's own test - the game's pixel cull is one global for every model. The sphere is the one TestVisibility takes
// (SlModel +0xc -> +0x20, 0x30 bytes each, index = the command's u16 +6: centre x y z, radius), placed by the instance matrix (0x120 bytes, rows at +0).
// 0 = not on this track: Burning Rangers (wall fittings) and Billy Hatcher (the cave's crystals), whose bakes are hardly plants
float foliage_low() {
    return host_config().foliage < 0.5f ? g_foliage_low.load(std::memory_order_relaxed) : 0.0f;
}
bool foliage_small(uint32_t model, uint32_t vcmd, uint32_t inst, const float eye[3], float limit) {
    const auto f = [](uint32_t a) { float x; const uint32_t u = ld32(a); std::memcpy(&x, &u, 4); return x; };
    const uint32_t info = ld32(model + 0xc), spheres = info ? ld32(info + 0x20) : 0;
    if (!spheres) return false;
    const uint32_t s = spheres + 0x30 * ld16(vcmd + 6);
    const float c[3] = {f(s), f(s + 4), f(s + 8)}, radius = f(s + 12);
    float d2 = 0, scale2 = 0;
    for (int k = 0; k < 3; ++k) {
        float w = f(inst + 0x30 + 4 * k), len2 = 0;
        for (int r = 0; r < 3; ++r) w += c[r] * f(inst + 0x10 * r + 4 * k), len2 += f(inst + 0x10 * k + 4 * r) * f(inst + 0x10 * k + 4 * r);
        d2 += (w - eye[k]) * (w - eye[k]), scale2 = std::max(scale2, len2);
    }
    return radius * radius * scale2 < limit * limit * d2;
}
void setup_instances_pvs(CPUState* c) {
    const uint32_t self = c->r[0], work = c->r[2];
    const bool veg = g_mobile_vegetation.load() && self && ld32(self) == kVegetationModel && work;
    // the PC bake on the other tracks (game's own culling): the instances' LOD bytes from the parent's as below (owner, 2026-11-29,
    // Billy Hatcher crystals popping: the stale-temp-buffer LOD flip of 2026-11-22 was fixed on Ocean View only), and on
    // g_pc_veg_small_cull tracks the pixel cull at 3
    const bool pcveg = !veg && g_pc_vegetation.load() && self && work && pc_veg_model(ld32(self));
    const bool env_cull = self && work && ld32(self) == 0xb25adf2cu && g_pc_env_small_cull.load();
    const bool small_cull = (pcveg && g_pc_veg_small_cull.load()) || env_cull;
    // LIGHT DEBUG 17 PLANTS ALL DRAWN: exactly the build before the culling (all masks on, the game's pixel cull) - A/B
    const bool all_on = std::lround(host_config().light_debug) == 17;
    static uint64_t tally[4] = {}, calls = 0, overlaps = 0, returns = 0, held = 0, twice = 0, differ = 0, reused = 0;
    static uint64_t own_only = 0, game_only = 0;  // checker: our view test vs the game's
    static uint64_t last_frame = 0;
    static std::unordered_map<uint32_t, uint32_t> arr_src;  // this frame: work array -> the source it held
    if ((veg && !all_on) || small_cull) {
        std::lock_guard<std::mutex> lk(g_veg_mu);
        if (g_veg_inside++ == 0) {
            g_veg_pix = ld32(kPixelCull);
            const float three = env_cull ? 1.0f : 3.0f;
            uint32_t b;
            std::memcpy(&b, &three, 4);
            st32(kPixelCull, b);
        } else {
            ++overlaps;
        }
    }
    const uint32_t d4_before = work ? ld32(work + 0xd4) : 0;  // (the Dragon Canyon prewarm below: the command's own advance)
    // Dragon Canyon: the env pieces the area table leaves out from the camera's area but within kAreaPrewarm of the camera get their area bit on
    // for this one call now and then (each once per kAreaRedraw frames, at most kAreaPerFrame a frame), so the game builds them (place + view
    // test) and the prewarm below can draw them out of view; the bits are put back right after (owner 2026-12-15, cave-exit overhang:
    // its area bit is 0 from the lap-1 approach areas 160-162 / 47-49, 1 from area 50 - where it popped in at 78 units)
    const bool dc_env = self && work && ld32(self) == 0xb25adf2cu && host_config().racing_now && g_dc_track.load();
    const uint32_t cmd_pre = dc_env ? ld32(work + 0xd0) : 0, parent_pre = dc_env ? ld32(work + 0xc8) : 0;
    const bool mask_on_pre = cmd_pre && parent_pre && (ld32(parent_pre + 0x80) & ld32(cmd_pre + 8));
    std::vector<std::pair<uint32_t, uint32_t>> area_on;  // (word address, bit) switched on for this call
    std::vector<uint32_t> area_on_idx;                   // piece indices
    if (mask_on_pre && ld32(cmd_pre + 0x14) && (int32_t)ld32(work + 0xdc) >= 0) {
        constexpr float kAreaPrewarm = 200.0f;
        constexpr uint64_t kAreaRedraw = 600, kAreaPerFrame = 20;
        static std::mutex amu;
        static std::unordered_map<uint64_t, uint64_t> enabled_at;
        static uint64_t a_frame = 0, a_count = 0;
        std::lock_guard<std::mutex> lk(amu);
        const uint64_t now = gl_frame_count();
        if (now != a_frame) a_frame = now, a_count = 0;
        if (enabled_at.size() > 100000) enabled_at.clear();
        float fr[5][4], eye[3];
        if (a_count < kAreaPerFrame && gl_view_frustum(fr, eye)) {
            const uint32_t cnt = ld16(cmd_pre + 4), sec = ld32(work + 0xdc);
            const uint32_t table = ld32(work + 0xcc) + ld32(cmd_pre + 0x14), locals = ld32(work + 0xcc) + ld32(cmd_pre + 0xc);
            for (uint32_t i = 0; i < cnt && i < 4096 && a_count < kAreaPerFrame; ++i) {
                const uint32_t idx = i + cnt * sec, word = table + (idx >> 5) * 4;
                if ((ld32(word) >> (idx & 31)) & 1) continue;
                float q[3];
                for (int k = 0; k < 3; ++k) { const uint32_t u = ld32(locals + 64 * i + 0x30 + 4 * k); std::memcpy(&q[k], &u, 4); }
                if (std::fabs(q[0]) + std::fabs(q[1]) + std::fabs(q[2]) < 1e-3f) continue;  // (a world-space piece: no place to judge by)
                const float dx = q[0] - eye[0], dy = q[1] - eye[1], dz = q[2] - eye[2];
                if (dx * dx + dy * dy + dz * dz > kAreaPrewarm * kAreaPrewarm) continue;
                const uint64_t key = (uint64_t)locals + 64ull * i;
                auto it = enabled_at.find(key);
                if (it != enabled_at.end() && now - it->second < kAreaRedraw) continue;
                enabled_at[key] = now, ++a_count;
                st32(word, ld32(word) | (1u << (idx & 31)));
                area_on.emplace_back(word, idx & 31), area_on_idx.push_back(i);
            }
        }
    }
    fn_006d0d60_orig(c);
    for (auto it = area_on.rbegin(); it != area_on.rend(); ++it) st32(it->first, ld32(it->first) & ~(1u << it->second));
    if (g_pc_vegetation.load() && self && work && pc_veg_model(ld32(self))) {
        const uint32_t a0 = ld32(work + 0xe8);
        if (a0 && a0 == ld32(work + 0xd8)) veg_array_note(a0);
    }
    if (small_cull) {
        std::lock_guard<std::mutex> lk(g_veg_mu);
        if (--g_veg_inside == 0) st32(kPixelCull, g_veg_pix);
    }
    // FOLIAGE LOW (Ocean View's own view test further down has it too; Race of Ages draws the PC bake under the PC's own hash)
    if (const float low = foliage_low(); low > 0 && self && work && (pcveg || ld32(self) == 0x39b06974u)) {
        const uint32_t n0 = ld32(work + 0xe4), arr0 = ld32(work + 0xe8), cmd0 = ld32(work + 0xd0);
        float fr0[5][4], eye0[3];
        if (arr0 && arr0 == ld32(work + 0xd8) && cmd0 && gl_view_frustum(fr0, eye0))
            for (uint32_t i = 0; i < n0 && i < 4096; ++i) {
                const uint32_t a0 = arr0 + 0x120 * i;
                if (ld16(a0 + 0x88) > 1 && foliage_small(self, cmd0, a0, eye0, low)) st16(a0 + 0x88, 1);
            }
    }
    static uint64_t pc_lod_fixed = 0, pc_lod_set = 0;
    if (pcveg) {
        const uint32_t n0 = ld32(work + 0xe4), arr0 = ld32(work + 0xe8), parent0 = ld32(work + 0xc8);
        if (arr0 && arr0 == ld32(work + 0xd8) && parent0) {
            const uint32_t lod0 = ld32(parent0 + 0x84);
            for (uint32_t i = 0; i < n0 && i < 4096; ++i) {
                const uint32_t a0 = arr0 + 0x120 * i + 0x84;
                pc_lod_fixed += ld32(a0) != lod0, ++pc_lod_set;
                st32(a0, lod0);
            }
        }
    }
    // checker (owner, 2026-12-01, Burning Rangers with the PC environment: "still saw some light pop in ... some wall lights"):
    // the environment bake (the PC's under the Vita's hash b25adf2c) - its instances left out by the area tables (built for the
    // PC's areas, read with the Vita's camera area), culled by view / size, drawn; the camera areas seen ('[pvs] PC environment')
    if (self && work && ld32(self) == 0xb25adf2cu) {
        static uint64_t calls_e = 0, sector_e = 0, culled_e = 0, drawn_e = 0;
        static int64_t smin = 1 << 30, smax = -1;
        const uint32_t n2 = ld32(work + 0xe4), arr2 = ld32(work + 0xe8), vcmd2 = ld32(work + 0xd0);
        const int32_t sec2 = (int32_t)ld32(work + 0xdc);
        const uint32_t cnt2 = vcmd2 ? ld16(vcmd2 + 4) : 0, bits2 = vcmd2 ? ld32(vcmd2 + 0x14) : 0;
        if (sec2 >= 0) smin = std::min<int64_t>(smin, sec2), smax = std::max<int64_t>(smax, sec2);
        if (arr2 && arr2 == ld32(work + 0xd8))
            for (uint32_t i = 0; i < n2 && i < 4096; ++i) {
                bool in_sector = true;
                if (bits2 && sec2 >= 0) {
                    const uint32_t idx = i + cnt2 * (uint32_t)sec2;
                    in_sector = (ld32(ld32(work + 0xcc) + bits2 + (idx >> 5) * 4) >> (idx & 31)) & 1;
                }
                if (!in_sector) ++sector_e;
                else if (ld16(arr2 + 0x120 * i + 0x88) <= 1) ++culled_e;
                else ++drawn_e;
            }
        if (++calls_e % 300000 == 0) {  // (3000 until 2026-12-21: thousands of log lines a race)
            char b[300];
            std::snprintf(b, sizeof b, "[pvs] PC environment, last 300000 tests: %llu instances left out by the area tables, %llu out of view or too small, %llu drawn; camera areas %lld - %lld\n",
                          (unsigned long long)sector_e, (unsigned long long)culled_e, (unsigned long long)drawn_e, (long long)smin, (long long)smax);
            host_log(b);
            sector_e = culled_e = drawn_e = 0, smin = 1 << 30, smax = -1;
        }
    }
    // Dragon Canyon: the environment's PLACED pieces (their own origin) out of view within kEnvPrewarm of the camera drawn once in a while, so
    // they cast before they come into view (owner, 2026-12-15: "At the exit of the cave is a shadow that pops in right in front of me. Once its
    // there it stays" - [castchk] tap 4248: a placed piece, 963 indices, origin -78.5 44.2 152.2, 60 units up toward the sun - never drawn
    // until in view, then kept by the caster cache). At most kEnvPerFrame a frame, each once per kEnvRedraw frames; the world-space pieces
    // (origin 0 0 0: no place to judge by) left alone - the every-frame version of all of them was "very heavy on perf"
    if (self && work && ld32(self) == 0xb25adf2cu && host_config().racing_now && g_dc_track.load()) {
        constexpr float kEnvPrewarm = 200.0f;
        constexpr uint64_t kEnvRedraw = 600, kEnvPerFrame = 20;
        static std::unordered_map<uint64_t, uint64_t> last_forced;
        static uint64_t frame_at = 0, this_frame = 0;
        const uint64_t now = gl_frame_count();
        if (now != frame_at) frame_at = now, this_frame = 0;
        if (last_forced.size() > 100000) last_forced.clear();
        float fr[5][4], eye[3];
        const uint32_t vcmd3 = ld32(work + 0xd0);
        const int32_t sec3 = (int32_t)ld32(work + 0xdc);
        const uint32_t cnt3 = vcmd3 ? ld16(vcmd3 + 4) : 0, bits3 = vcmd3 ? ld32(vcmd3 + 0x14) : 0;
        const uint32_t parent3 = ld32(work + 0xc8);
        const uint32_t src3 = ld32(work + 0xcc) + (vcmd3 ? ld32(vcmd3 + 0xc) : 0);
        // CmdSetupInstancesPvs (disassembled): with the parent's mask on, it builds every piece of the group into the work array (+0xd8:
        // area bit off -> +0x88 1, else the placed matrix and the view test -> +0x88); if NONE is in view it drops the whole group (+0xe8 back
        // to the parent, +0xd4 = the command's jump) - so a group whose pieces are all out of view never reached this prewarm (owner 2026-12-15,
        // the cave-exit overhang's group: dropped until another of its pieces came into view at 78 units). Such a group is taken up here:
        // its built array is used, and if a piece is forced the command's normal advance restored (+0xe4 count, +0xe8 array, +0xd4 += size)
        const uint32_t d8 = ld32(work + 0xd8);
        const bool dropped = ld32(work + 0xe8) != d8 && vcmd3 && mask_on_pre && ld32(work + 0xd4) == ld32(vcmd3 + 0x10);
        const uint32_t n3 = dropped ? cnt3 : ld32(work + 0xe4), arr3 = dropped ? d8 : ld32(work + 0xe8);
        const uint64_t forced_before = this_frame;
        if (arr3 && arr3 == d8 && parent3 && gl_view_frustum(fr, eye))
            for (uint32_t i = 0; i < n3 && i < 4096 && this_frame < kEnvPerFrame; ++i) {
                const uint32_t a = arr3 + 0x120 * i;
                if (ld16(a + 0x88) > 1) continue;
                bool area_off = false;
                if (bits3 && sec3 >= 0) {
                    const uint32_t idx = i + cnt3 * (uint32_t)sec3;
                    area_off = !((ld32(ld32(work + 0xcc) + bits3 + (idx >> 5) * 4) >> (idx & 31)) & 1);
                }
                // an area-table-off piece has no matrix built unless its bit was switched on for this call (above)
                if (area_off && std::find(area_on_idx.begin(), area_on_idx.end(), i) == area_on_idx.end()) continue;  // (not built by the game)
                float p[3];
                for (int k = 0; k < 3; ++k) { const uint32_t b = ld32(a + 0x30 + 4 * k); std::memcpy(&p[k], &b, 4); }
                if (std::fabs(p[0]) + std::fabs(p[1]) + std::fabs(p[2]) < 1e-3f) continue;  // (a world-space piece)
                const float dx = p[0] - eye[0], dy = p[1] - eye[1], dz = p[2] - eye[2];
                if (dx * dx + dy * dy + dz * dz > kEnvPrewarm * kEnvPrewarm) continue;
                const uint64_t key = (uint64_t)src3 + 64ull * i;
                auto lf = last_forced.find(key);
                if (lf != last_forced.end() && now - lf->second < kEnvRedraw) continue;
                last_forced[key] = now;
                st16(a + 0x88, 2);
                if (!ld32(a + 0x80)) st32(a + 0x80, ld32(parent3 + 0x80));
                ++this_frame;
            }
        if (dropped && this_frame > forced_before) {
            st32(work + 0xe4, cnt3), st32(work + 0xe8, d8), st32(work + 0xd4, d4_before + ld16(vcmd3 + 2));
        }
    }
    if (!veg) {
        // checker only (owner, 2026-11-23: "did you confirm foliage trimming?" - the PC vegetation bake on the other tracks runs
        // on the game's own logic, nothing changed here): the game's results for that model - culled out of view / too small
        // (+0x88 == 1 with the sector bit set), left out by the sector, drawn
        if (self && work && ld32(self) == kVegetationModel) {
            static uint64_t calls_g = 0, culled_g = 0, sector_g = 0, drawn_g = 0;
            const uint32_t n2 = ld32(work + 0xe4), arr2 = ld32(work + 0xe8), vcmd2 = ld32(work + 0xd0);
            const int32_t sec2 = (int32_t)ld32(work + 0xdc);
            const uint32_t cnt2 = vcmd2 ? ld16(vcmd2 + 4) : 0, bits2 = vcmd2 ? ld32(vcmd2 + 0x14) : 0;
            if (arr2 && arr2 == ld32(work + 0xd8))
                for (uint32_t i = 0; i < n2 && i < 4096; ++i) {
                    const uint32_t a2 = arr2 + 0x120 * i;
                    bool in_sector = true;
                    if (bits2 && sec2 >= 0) {
                        const uint32_t idx = i + cnt2 * (uint32_t)sec2;
                        in_sector = (ld32(ld32(work + 0xcc) + bits2 + (idx >> 5) * 4) >> (idx & 31)) & 1;
                    }
                    if (!in_sector) ++sector_g;
                    else if (ld16(a2 + 0x88) <= 1) ++culled_g;
                    else ++drawn_g;
                }
            if (++calls_g % 300000 == 0) {
                char b[420];
                std::snprintf(b, sizeof b, "[pvs] PC vegetation, last 300000 tests: %llu out of view or too small%s, %llu left out by the sector, %llu drawn; LOD bytes set %llu, %llu were stale\n",
                              (unsigned long long)culled_g, small_cull ? " (pixel cull 3)" : "", (unsigned long long)sector_g, (unsigned long long)drawn_g,
                              (unsigned long long)pc_lod_set, (unsigned long long)pc_lod_fixed);
                host_log(b);
                culled_g = sector_g = drawn_g = 0;
                pc_lod_set = pc_lod_fixed = 0;
            }
        }
        return;
    }
    std::lock_guard<std::mutex> lk(g_veg_mu);
    if (!all_on && --g_veg_inside == 0) st32(kPixelCull, g_veg_pix);
    const uint64_t now = gl_frame_count();
    const uint32_t n = ld32(work + 0xe4), arr = ld32(work + 0xe8);
    // checker (owner, 2026-11-22: plant draws drop on every other frame, x3 temp buffers did not change it): per frame parity, the
    // tests and plants in view, and how many different cull matrices (work +0x80, TestVisibility's view transform) a frame tests with
    static uint64_t par_calls[2] = {}, par_in[2] = {}, cams_sum = 0, cam_frames = 0, par_frames[2] = {};
    static std::set<uint64_t> cams;
    static uint64_t prev_cam = 0, cam_changes = 0;
    if (now != last_frame) {
        if (last_frame) cams_sum += cams.size(), ++cam_frames, ++par_frames[last_frame & 1];
        cams.clear();
        arr_src.clear(), last_frame = now;
    }
    {
        uint64_t hsh = 1469598103934665603ull;
        for (uint32_t k = 0; k < 64; k += 4) hsh = (hsh ^ ld32(work + 0x80 + k)) * 1099511628211ull;
        cams.insert(hsh);
        if (hsh != prev_cam) ++cam_changes, prev_cam = hsh;
        ++par_calls[now & 1];
    }
    if (arr && arr == ld32(work + 0xd8)) {
        const uint32_t tab = ld32(work + 0xd0), src = ld32(work + 0xcc) + (tab ? ld32(tab + 0xc) : 0);
        // The instances' LOD bytes (+0x84, one per SelectLod command; 0xff = not chosen yet): SlModel::Render sets the parent's from
        // its caller (ELF 0x6c155c) and CmdSetupInstancesPvs copies the parent's +0x80 and +0x110 into each instance but not +0x84,
        // so CmdSelectLod (0x6c0204: picks only where the byte is 0xff) kept what was left in the frame's temp buffer - two
        // buffers in turn: the PC bake's segments drawn on one frame and not the next (owner, 2026-11-22: 300 one-frame dips in
        // 600 frames, the same instances in view on even and odd frames; the mobile bake has no LOD ranges, so no effect there)
        const uint32_t parent = ld32(work + 0xc8), lod = parent ? ld32(parent + 0x84) : 0xffffffffu;
        for (uint32_t i = 0; i < n && i < 4096; ++i) st32(arr + 0x120 * i + 0x84, lod);
        static int lod_logged = 0;
        if (lod_logged++ < 2) {
            char b[120];
            std::snprintf(b, sizeof b, "[pvs] vegetation instance LOD bytes set from the parent's: %08x\n", lod);
            host_log(b);
        }
        auto ins = arr_src.emplace(arr, src);
        if (!ins.second && ins.first->second != src) ++reused, ins.first->second = src;
        // Our own view test (owner, 2026-11-23: "full trees pop in and out" - the game's per-instance test still flipped 64-327
        // plants a log line past the hold; it uses the bake's cull spheres and the pixel cull, neither made for the converted PC
        // bake): a plant is in view when a kVegRadius sphere kVegLift above its origin (instance matrix row 3, +0x30) touches the
        // camera's frustum (no far plane) within kVegFar. The game's own result is kept for the checker.
        constexpr float kVegRadius = 25.0f, kVegLift = 8.0f, kVegFar = 800.0f;
        float fr[5][4], eye[3];
        const bool own = gl_view_frustum(fr, eye);
        const float low = foliage_low();
        // The bake's per-sector bitfield (owner, 2026-11-23, option 1 "fix the palm conversion": captures 2050-2381 - palms with
        // different part sets on one exact world matrix; the PC bake has the same positions in several groups, 159 / 244 / 298
        // twice, no LOD command, and picks the version per camera sector): CmdSetupInstancesPvs (0x6c0d60) tests bit
        // index + count x sector of the table at work +0xcc + cmd +0x14 and leaves the instance culled (+0x88 = 1) when it is
        // clear. An instance the sector leaves out stays out: the own view test, the hold and PLANTS ALL DRAWN brought them
        // all back - every version of each palm drawn (two sets of leaves / stems, the crowding, the heat).
        const int32_t sector = (int32_t)ld32(work + 0xdc);
        const uint32_t vcmd = ld32(work + 0xd0), vcount = vcmd ? ld16(vcmd + 4) : 0, vbits = vcmd ? ld32(vcmd + 0x14) : 0;
        const bool use_bits = vbits && sector >= 0 && sector < 4096;
        const uint32_t bits_base = ld32(work + 0xcc) + vbits;
        if (sector >= 0) g_veg_sector_min = std::min<int64_t>(g_veg_sector_min, sector), g_veg_sector_max = std::max<int64_t>(g_veg_sector_max, sector);
        else ++g_veg_no_sector;
        for (uint32_t i = 0; i < n && i < 4096; ++i) {
            const uint32_t a = arr + 0x120 * i, game_r = ld16(a + 0x88), key = src + 64 * i;
            if (use_bits) {
                const uint32_t idx = i + vcount * (uint32_t)sector;
                if (!((ld32(bits_base + (idx >> 5) * 4) >> (idx & 31)) & 1)) {
                    st16(a + 0x88, 1), st32(a + 0x80, 0u), ++g_veg_sector_off;
                    continue;
                }
            }
            uint32_t r = game_r;
            if (own) {
                float p[3];
                for (int k = 0; k < 3; ++k) {
                    const uint32_t bits = ld32(a + 0x30 + 4 * k);
                    std::memcpy(&p[k], &bits, 4);
                }
                p[1] += kVegLift;
                bool in = true;
                for (int pl = 0; pl < 5 && in; ++pl) in = fr[pl][0] * p[0] + fr[pl][1] * p[1] + fr[pl][2] * p[2] + fr[pl][3] >= -kVegRadius;
                const float dx = p[0] - eye[0], dy = p[1] - eye[1], dz = p[2] - eye[2];
                in = in && dx * dx + dy * dy + dz * dz < kVegFar * kVegFar;
                r = in ? 3 : 1;
                if (in && game_r <= 1) ++own_only;
                if (!in && game_r > 1) ++game_only;
                st16(a + 0x88, r);
            }
            if (own && r > 1 && low > 0 && vcmd && foliage_small(self, vcmd, a, eye, low)) {
                st16(a + 0x88, 1), st32(a + 0x80, 0u);
                continue;
            }
            VegSeen& sn = g_veg_seen[key];
            bool on = r > 1;
            if (sn.tested == now) {
                ++twice;
                if ((sn.res > 1) != on) ++differ;
            }
            sn.tested = now, sn.res = (uint8_t)r;
            if (on) {
                if (sn.cull && sn.cull > sn.on && now - sn.cull <= kVegHold) ++returns;
                sn.on = now;
            } else {
                if (sn.on && now - sn.on <= kVegHold) on = true, ++held;
                sn.cull = now;
            }
            // CmdTestVisibilityNoSpherePvs (ELF 0x6c0520) culls an instance whose +0x88 is 1 before it looks at the mask (owner,
            // 2026-11-21: "still flickers" either way - the hold and PLANTS ALL DRAWN only set the mask): the result itself
            if ((on || all_on) && r <= 1) st16(a + 0x88, all_on ? 3 : 2);
            // the mask: the parent's, which CmdSetupInstancesPvs copied in (owner, 2026-11-23: "some trees seem to have two sets
            // of leaves ... two sets of stems", "WAY too abundant"; captures 4695-5363: identical palm draws repeated, near and
            // far parts at one spot) - its bits pick the render pass (CmdTestVisibilityNoSpherePvs tests them against the
            // command's, 0x12 in this bake); all ones (2026-11-20) let every palm through every pass's commands. Culled: 0.
            if (!(on || all_on)) st32(a + 0x80, 0u);
            ++tally[r < 3 ? r : 3];
            if (r > 1) ++par_in[now & 1];
        }
    }
    if (cam_frames >= 600) {
        char b[300];
        std::snprintf(b, sizeof b, "[pvs] vegetation by frame parity, last 600 frames: even %llu frames %llu tests %llu in view, odd %llu frames %llu tests %llu in view; cull matrices per frame %.2f, changes between tests %llu\n",
                      (unsigned long long)par_frames[0], (unsigned long long)par_calls[0], (unsigned long long)par_in[0],
                      (unsigned long long)par_frames[1], (unsigned long long)par_calls[1], (unsigned long long)par_in[1],
                      (double)cams_sum / cam_frames, (unsigned long long)cam_changes);
        host_log(b);
        par_calls[0] = par_calls[1] = par_in[0] = par_in[1] = par_frames[0] = par_frames[1] = 0, cams_sum = cam_frames = cam_changes = 0;
    }
    if (g_veg_seen.size() > 200000) g_veg_seen.clear();
    if (++calls % 3000 == 0) {  // checker
        char b[520];
        std::snprintf(b, sizeof b, "[pvs] vegetation instances, last 3000 tests: %llu outside the view or too small (%llu held), %llu partly in view, %llu in view; back within %llu frames of a cull %llu; overlapping calls %llu; tested twice in a frame %llu (results differ %llu); work arrays reused for another group %llu; our test in view where the game culled %llu, culled where the game drew %llu; camera sectors %lld - %lld (bake: 289), tests without a sector %llu, instances left out by the sector %llu\n",
                      (unsigned long long)tally[1], (unsigned long long)held, (unsigned long long)tally[2], (unsigned long long)tally[3],
                      (unsigned long long)kVegHold, (unsigned long long)returns, (unsigned long long)overlaps, (unsigned long long)twice,
                      (unsigned long long)differ, (unsigned long long)reused, (unsigned long long)own_only, (unsigned long long)game_only,
                      (long long)g_veg_sector_min, (long long)g_veg_sector_max, (unsigned long long)g_veg_no_sector,
                      (unsigned long long)g_veg_sector_off);
        g_veg_sector_min = 1 << 30, g_veg_sector_max = -1, g_veg_sector_off = g_veg_no_sector = 0;
        host_log(b);
        tally[0] = tally[1] = tally[2] = tally[3] = 0, held = returns = overlaps = twice = differ = reused = own_only = game_only = 0;
    }
}
// The renderer's per-frame temp buffers (owner, 2026-11-22: Ocean View's trees flicker; the plant draws drop on every other frame,
// 300 one-frame dips in 600 with every instance forced visible): SlGraphicsAllocator_Platform::TempAlloc (ELF 0x351f70) bumps
// the current buffer's offset with no bound check, and CmdAllocWorkInstances takes 0x120 bytes x the group's instance count from
// it - the PC's vegetation bake has far more instances than the mobile one these buffers were sized for (SlRenderer_Platform::
// Init: size and count from its init block +0x2c / +0x30), so a frame's allocations ran into the next buffer, the frame being
// drawn. The engine's RequestDoubleTempAllocBufferSize is an empty stub on Android. The buffers are made kTempScale x larger.
// (8 since 2026-12-01: Burning Rangers with the PC environment - its instanced pieces (CmdAllocWorkInstances) peaked at 1104 KB
// of the 256 KB, 1,164-9,074 allocations past the end every 600 frames: the overrun wrote into whatever followed - the water
// end-of-frame hang and the bus error in SlResourceDatabase::FindResourceByHash (owner: "froze", "crashed shortly after"))
constexpr uint32_t kTempScale = 8;  // (3 on 2026-11-22: not the cause - peak 168 KB of the game's 256 KB; the checker stays)
// ... the number of buffers (owner, same day: the LOD bytes fixed, the dips stay - every other frame, in step with the two
// buffers; the frame being drawn may still read its buffer while the game fills the next-but-one): 4 (TempAllocSwitchBuffers
// steps (index + 1) % count). Dips gone = the game ran ahead of the draw by more than one frame.
constexpr uint32_t kTempCount = 2;  // (4 for one test, 2026-11-22: moved the dips to 1 in 4 - the cause was segment_render's range check)
void temp_alloc_init(CPUState* c) {
    const uint32_t size = c->r[0], count = c->r[1];
    c->r[0] = size * kTempScale;
    c->r[1] = std::max(count, kTempCount);
    fn_003681b8_orig(c);
    char b[160];
    std::snprintf(b, sizeof b, "[tempalloc] render temp buffers: %u x %u KB (the game's %u x %u KB)\n", std::max(count, kTempCount),
                  size * kTempScale / 1024, count, size / 1024);
    host_log(b);
}
// checker: per buffer, the most used in a frame (as a share of the game's own size) and any allocation past its end
void temp_alloc(CPUState* c) {
    const uint32_t self = c->r[0];
    fn_00361f70_orig(c);
    if (!self) return;
    const uint32_t idx = ld32(self + 0xc), at = ld32(ld32(self + 0x4) + idx * 4), end = ld32(ld32(self + 0x8) + idx * 4),
                   base = ld32(ld32(self) + idx * 4);
    static uint32_t peak = 0, over = 0;
    static uint64_t next = 600;
    peak = std::max(peak, at - base);
    if (at > end) ++over;
    if (gl_frame_count() >= next) {
        next = gl_frame_count() + 600;
        char b[200];
        std::snprintf(b, sizeof b, "[tempalloc] last 600 frames: peak %u KB of %u KB (%.0f%% of the game's size), past the end %u\n",
                      peak / 1024, (end - base) / 1024, 100.0 * peak * kTempScale / std::max<uint32_t>(end - base, 1), over);
        host_log(b);
        peak = over = 0;
    }
}
// gate checker (gles_host gate_frame_end): per frame, the models whose sector test ran and the camera's sector
std::mutex g_pvsf_mu;
uint64_t g_pvsf_frame = 0;
std::set<uint32_t> g_pvsf_cur, g_pvsf_prev;
int64_t g_pvsf_sector = -1, g_pvsf_sector_prev = -1;
void pvs_frame_note(uint32_t model, int64_t sector) {
    std::lock_guard<std::mutex> lk(g_pvsf_mu);
    const uint64_t f = gl_frame_count();
    if (f != g_pvsf_frame) {
        g_pvsf_prev.swap(g_pvsf_cur), g_pvsf_cur.clear(), g_pvsf_sector_prev = g_pvsf_sector, g_pvsf_frame = f;
    }
    g_pvsf_cur.insert(model);
    if (sector >= 0) g_pvsf_sector = sector;
}
}  // namespace
std::string pvs_frame_report() {
    std::lock_guard<std::mutex> lk(g_pvsf_mu);
    std::string r = "camera sector " + std::to_string(g_pvsf_sector) + " (last frame " + std::to_string(g_pvsf_sector_prev) + "); sector-tested models new this frame:";
    int n = 0;
    for (uint32_t m : g_pvsf_cur)
        if (!g_pvsf_prev.count(m) && n++ < 24) {
            char b[12];
            std::snprintf(b, sizeof b, " %08x", m);
            r += b;
        }
    if (!n) r += " none";
    return r + " (" + std::to_string(g_pvsf_cur.size()) + " tested this frame)";
}
namespace {
// checker (owner, 2026-12-01, Burning Rangers with the PC's 13 area models: "many textures on burning are now black" - captures
// 1663 / 6164 / 8136: no draw changes the black wall pixels): per model, the sector tests run and how many found the camera's
// entry 0 in the command's per-sector table (SlModel::CmdTestVisibilityPvsSector 0x6c1148: cmd = work +0xd0; culled when the
// instance's mask (work +0xe8 -> +0x80) lacks cmd +0xc, or when the word at work +0xcc + cmd +0x14 + sector x 4 is 0), every 600 frames
std::mutex g_secchk_mu;
std::map<uint32_t, std::array<uint64_t, 4>> g_secchk;  // model -> tests, sector entry 0, no sector, mask off
void sector_check(uint32_t model, uint32_t work, uint32_t mask_at) {  // mask_at: cmd +0xc (cmd 14), +8 (cmd 15), 0 none
    const int32_t sec = (int32_t)ld32(work + 0xdc);
    const uint32_t cmd = ld32(work + 0xd0), blk = ld32(work + 0xcc);
    const uint32_t inst = ld32(work + 0xe8);
    int state = 2;
    if (mask_at && cmd && inst && !(ld32(inst + 0x80) & ld32(cmd + mask_at))) state = 3;
    else if (cmd && blk && sec >= 0) state = ld32(blk + (uint32_t)sec * 4 + ld32(cmd + 0x14)) ? 0 : 1;
    static uint64_t next = 600;
    std::lock_guard<std::mutex> lk(g_secchk_mu);
    auto& e = g_secchk[model];
    ++e[0];
    if (state) ++e[state];
    if (gl_frame_count() >= next) {
        next = gl_frame_count() + 600;
        std::string r = "[sectest] last 600 frames, sector " + std::to_string(sec) + ", model: tests / sector entry 0 / no sector / mask off:";
        int n = 0;
        for (auto& kv : g_secchk) {
            if (n++ >= 60) break;
            char b[80];
            std::snprintf(b, sizeof b, " %08x %llu/%llu/%llu/%llu", kv.first, (unsigned long long)kv.second[0], (unsigned long long)kv.second[1],
                          (unsigned long long)kv.second[2], (unsigned long long)kv.second[3]);
            r += b;
        }
        host_log(r + "\n");
        g_secchk.clear();
    }
}
template <void (*Orig)(CPUState*)>
void no_sector_visibility(CPUState* c) {
    if (c->r[0] && c->r[2]) pvs_frame_note(ld32(c->r[0]), (int32_t)ld32(c->r[2] + 0xdc));
    if (c->r[0] && c->r[2])
        sector_check(ld32(c->r[0]), c->r[2], Orig == fn_006d1148_orig ? 0xc : Orig == fn_006d062c_orig ? 8 : 0);
    if (g_mobile_vegetation.load() && c->r[0]) {  // checker: the first models tested on such a track, and whether one matched
        static std::mutex mu;
        static std::set<uint32_t> seen;
        static bool matched = false;
        const uint32_t h = ld32(c->r[0]);
        std::lock_guard<std::mutex> lk(mu);
        if ((seen.size() < 12 && seen.insert(h).second) || (h == kVegetationModel && !matched)) {
            if (h == kVegetationModel) matched = true;
            char b[120];
            std::snprintf(b, sizeof b, "[pvs] sector test on model %08x (this %08x)%s\n", h, c->r[0],
                          h == kVegetationModel ? " = mobile vegetation: no sector" : "");
            host_log(b);
        }
    }
    // (the vegetation bake ran without a sector here from 2026-11-19 - mobile's bake was in mobile's sector numbering; the PC
    // bake's tables select its palms' versions by sector, 2026-11-23: with its sector like every model)
    // (LIGHT DEBUG 18 'NO SECTOR CULLING' - checker, owner 2026-11-24: shadows popping in on entering Samba Studios' hangars;
    // the hangars' chunks are drawn - and cast - only once the camera's sector lists them)
    bool shell = false;
    if (g_sb_pvs.load() && c->r[0]) {
        const uint32_t h = ld32(c->r[0]);
        for (uint32_t m : kSbNoPvsModels) shell = shell || h == m;
    }
    if (g_no_pvs_track.load() && c->r[0]) {
        const uint32_t h = ld32(c->r[0]);
        for (uint32_t m : kNoPvsModels) shell = shell || h == m;
        ++g_pvs_tests;
        if (shell) ++g_no_pvs_hits;
        static uint64_t next = 0;
        if (gl_frame_count() >= next) {
            next = gl_frame_count() + 600;
            char b[160];
            std::snprintf(b, sizeof b, "[pvs] studio shells drawn without the sector lists: %llu of %llu sector tests, %llu stale sector lists cleared (600 frames)\n",
                          (unsigned long long)g_no_pvs_hits.exchange(0), (unsigned long long)g_pvs_tests.exchange(0), (unsigned long long)g_pvs_stale.exchange(0));
            host_log(b);
        }
    }
    if (c->r[0] && !shell) {
        const uint32_t h = ld32(c->r[0]);
        for (uint32_t m : kNoPvsBoostModels) shell = shell || h == m;
        if (shell) {
            static uint64_t next = 0;
            ++g_boost_pvs_hits;
            if (gl_frame_count() >= next) {
                next = gl_frame_count() + 1800;
                host_log("[pvs] boost pads / gates drawn without the sector lists: " + std::to_string(g_boost_pvs_hits.exchange(0)) +
                         " tests (1800 frames)\n");
            }
        }
    }
    if (host_config().pvs_sector_culling && std::lround(host_config().light_debug) != 18 && !shell) {
        Orig(c);
        return;
    }
    uint32_t w = c->r[2], sector = ld32(w + 0xdc);
    st32(w + 0xdc, 0xffffffffu);
    Orig(c);
    st32(w + 0xdc, sector);
    // (a reset of work +0x10c for these models was tried 2026-11-25: 0 stale lists found - not the cause, removed)
}

// Field of view (owner, 2026-10-27): SlCameraComponentFovInstance::UpdateFOV (this = r0) eases the camera's FOV, held
// at this+0, toward its definition's target and reads it back next frame; the field is returned to the game's own value
// before the update and widened after it, so the easing is unchanged and every reader sees the wider FOV.
void camera_update_fov(CPUState* c) {
    const float k = host_config().fov_scale;
    const uint32_t self = c->r[0];
    if (k == 1.0f || !self) {
        fn_006f362c_orig(c);
        gl_set_near_ratio(1.0f);
        return;
    }
    auto rdf = [](uint32_t a) { uint32_t w = ld32(a); float f; std::memcpy(&f, &w, 4); return f; };
    auto wrf = [](uint32_t a, float f) { uint32_t w; std::memcpy(&w, &f, 4); st32(a, w); };
    wrf(self, rdf(self) / k);
    fn_006f362c_orig(c);
    const float fov = rdf(self);
    static int logged = 0;
    if (logged++ < 3) {
        char b[96];
        std::snprintf(b, sizeof b, "[camera] FOV %.3f -> %.3f (x%.2f)\n", fov, fov * k, k);
        host_log(b);
    }
    wrf(self, fov * k);
    // the near plane in by the same widening (gles_host.cpp glUniformMatrix4fv: the camera dipped into the water)
    const float rad = 3.14159265f / 360.0f;
    if (fov > 1.0f && fov * k < 170.0f) gl_set_near_ratio(std::tan(fov * rad) / std::tan(fov * k * rad));
    // (a sideways-only variant - the drawn vertical brought back to the game's - looked squished, owner 2026-10-27:
    // reverted and removed)
}

// Opponents (owner, 2026-10-28: "locked racers do not appear in races; exclude Eggman"). The single-player starts
// (ciOSStartGame::GPStart / WorldTourStart / QuickRaceStart / Daily- / WeeklyChallengeStart) fill the grid from
// FeGameDatabaseHelpers::GetAIUseableAllCharacters. Its result is rewritten in place without the locked racers, kept
// Eggman. "Locked" as on the character select (the silhouettes, charselect_is_locked): EconomyInfo Locked (+0xc) and
// not ciOSCharacterSelect::IsPurchasedOrLoanedOnline (which reads only the EconomyInfo: +9 / +0xa, online loans).
// (First tries: GetAIUseableUnlockedCharacters, the online list, and RacerInfo +0x1f0 (purchased) both left 4 racers +
// Eggman: crashes in World Tour, then a second Sonic.) Fewer than kGridFill left: the kept racers are repeated in turn
// up to kGridFill (never past the list's own length): the starts take each opponent out of the list after drawing it
// (ciOSStartGame::RemoveCharacterFromList, first match only), and a short list ran dry (STLport out_of_range in
// GetRandomAvailableCharacter). At least 2 distinct racers must stay (else unchanged): GetRandomAvailableCharacter
// re-rolls while it draws the excluded racer (the player's).
constexpr uint32_t kRacerEconomy = 0x00492d28;  // FeGameDatabaseHelpers::GetCharactersEconomyInfo(RacerInfo*)
const uint32_t kRacerDirName = 0x10;            // RacerInfo field: char* directory name (GameDatabase::FindRacerByDirectoryName)
const uint32_t kGridFill = 10;                  // 8 racers per race, and a margin
void ai_useable_all_characters(CPUState* c) {
    const uint32_t out = c->r[0];
    fn_004c6668_orig(c);  // out = vector<RacerInfo*> {begin, end, capacity}
    auto name = [](uint32_t r) {
        std::string t;
        for (uint32_t a = r ? ld32(r + kRacerDirName) : 0; a && t.size() < 32; ++a) {
            char ch = (char)ld8(a);
            if (!ch) break;
            t += (char)std::tolower((unsigned char)ch);
        }
        return t;
    };
    const uint32_t ob = ld32(out), oe = ld32(out + 4);
    std::vector<uint32_t> keep;
    std::string kept, dropped;
    for (uint32_t a = ob; a && a < oe; a += 4) {
        const uint32_t r = ld32(a);
        const std::string n = name(r);
        const uint32_t eco = guest_invoke(c, kRacerEconomy, {r});
        const bool lockflag = eco && ld8(eco + kEconLocked);
        const bool bought = eco && guest_invoke(c, kIsPurchasedOrLoaned, {0, eco});
        const bool locked = lockflag && !bought;
        const char* f = !eco ? "(no economy)" : locked ? "(locked)" : bought ? "(owned)" : "(buyable)";
        // (the racers sold for stars - AGES and the custom characters - only once bought: "AGES is in my race even though i havent unlocked him",
        // owner, 2026-12-26: buyable, so not Locked, since stars alone buy him)
        const bool unbought = !bought && star_racer(sumohash(n.c_str()));
        if (unbought) f = "(for sale)";
        if ((!locked && !unbought) || n == "eggman")
            keep.push_back(r), kept += " " + n + f;
        else
            dropped += " " + n;
    }
    const bool apply = keep.size() >= 2;
    uint32_t len = (oe - ob) / 4;
    if (apply) {
        const uint32_t fill = std::max<uint32_t>((uint32_t)keep.size(), std::min(kGridFill, len));
        for (uint32_t i = 0; i < fill; ++i) st32(ob + 4 * i, keep[i % keep.size()]);
        st32(out + 4, ob + 4 * fill);
        len = fill;
    }
    static int logged = 0;
    if (logged < 40) {
        ++logged;
        host_log("[opponents] " + std::to_string((oe - ob) / 4) + " AI racers -> " + std::to_string(len) + "; " +
                 (apply ? "kept:" + kept + "; left out (locked):" + (dropped.empty() ? " none" : dropped) +
                              (keep.size() < kGridFill && keep.size() < (oe - ob) / 4 ? " (repeated to fill)" : "")
                        : std::string("fewer than 2 would stay: list unchanged")) + "\n");
    }
}

void start_boost_level(CPUState* c) {
    c->r[0] = 3;
    c->r[15] = c->r[14];
}
void start_boost_consume(CPUState* c) { c->r[15] = c->r[14]; }

// All-Star coming back when it ended (owner, 2026-11-02: always a second one, once one after another until the race ended):
// the game's own All-Star (RacerAllStarPower::Enable) sits in inventory context 3, which UpdateState_InitTrigger empties
// and Stop leaves; the item-box All-Star sits in the racer's normal context (drive mode 0..2), which nothing empties, so
// it reappeared there. It is taken out of the normal context as the All-Star starts.
constexpr uint32_t kInventoryRemoveWeapon = 0x00548a94;   // Inventory::RemoveWeapon(slot), in the current context
// RacerAllStarPower +0x2c: 1 while no All-Star runs (Start checks it)
constexpr uint32_t kAspState = 0x2c;
constexpr uint32_t kAspRacer = 0x18, kRacerDriveMode = 0x9d88, kRacerDefOffset = 0x20, kDefAllStarWeapon = 0x31c;
constexpr uint32_t kInvContext = 0x190, kInvEnabled = 0x198;
constexpr uint32_t kInvSlots = 4;
int allstar_slot_of(CPUState* c, uint32_t inv) {
    for (uint32_t i = 0; i < kInvSlots; ++i)
        if (guest_invoke(c, kInventoryGetWeaponInSlot, {inv, i}) == kAllStarWeapon) return (int)i;
    return -1;
}
bool allstar_slot(CPUState* c, uint32_t asp) {
    uint32_t inv = ld32(asp + kAspInventory);
    return inv && allstar_slot_of(c, inv) >= 0;
}
uint32_t g_allstar_asp = 0;  // the player's RacerAllStarPower while an All-Star runs: the logs below
void allstar_log(CPUState* c, const char* what, uint32_t extra) {
    static int logged = 0;
    if (!g_allstar_asp || logged >= 80) return;
    ++logged;
    const uint32_t asp = g_allstar_asp, inv = ld32(asp + kAspInventory), racer = ld32(asp + kAspRacer);
    if (!racer) return;
    const uint32_t def = ld32(racer + kRacerDefOffset);
    char b[200];
    std::snprintf(b, sizeof b, "[allstar] %s (%u): state %u, drive mode %d, power weapon %d, context %u, enabled %u, slots %d %d\n", what, extra,
                  ld32(asp + kAspState), (int)ld32(racer + kRacerDriveMode), def ? (int)ld32(def + kDefAllStarWeapon) : -2,
                  inv ? ld32(inv + kInvContext) : 99, inv ? ld32(inv + kInvEnabled) : 99,
                  inv ? (int)guest_invoke(c, kInventoryGetWeaponInSlot, {inv, 0}) : -2,
                  inv ? (int)guest_invoke(c, kInventoryGetWeaponInSlot, {inv, 1}) : -2);
    host_log(b);
}
void allstar_init_trigger(CPUState* c) {
    const uint32_t asp = c->r[0], inv = ld32(asp + kAspInventory), racer = ld32(asp + kAspRacer);
    const uint32_t type = ld32(racer + kRacerType);
    if (inv && !(type >= 7 && type <= 9)) {
        const uint32_t r0 = c->r[0], r1 = c->r[1];
        for (uint32_t i = 0; i < kInvSlots; ++i) {
            if (guest_invoke(c, kInventoryGetWeaponInSlot, {inv, i}) != kAllStarWeapon) continue;
            guest_invoke(c, kInventoryRemoveWeapon, {inv, i});
            host_log("[allstar] item-box All-Star taken out of slot " + std::to_string(i) + "\n");
        }
        c->r[0] = r0, c->r[1] = r1;
        g_allstar_asp = asp;
        allstar_log(c, "starting", 0);
    }
    fn_0057b7c0_orig(c);
}
void allstar_pending_weapon(CPUState* c) {
    const uint32_t asp = c->r[0];
    // A custom racer's All-Star has no attack (owner, 2026-12-25: flight and the speed boost only): AllStarBaseWeaponType in Racers.dat is no
    // weapon the game knows, so RacerInfo::Populate leaves -1, which AddWeapon would take for an item. Marked as given; the inventory stays shut
    // (as InitTrigger left it) until Stop opens it again.
    const uint32_t racer = ld32(asp + kAspRacer), def = racer ? ld32(racer + kRacerDefOffset) : 0;
    if (def && (int32_t)ld32(def + kDefAllStarWeapon) < 0) {
        st32(asp + 0x70, 1);
        if (asp == g_allstar_asp) allstar_log(c, "no power weapon", 0);
        c->r[15] = c->r[14];
        return;
    }
    const bool mine = asp == g_allstar_asp, was = mine && ld32(asp + 0x70);
    fn_0057d10c_orig(c);
    if (mine && !was) {
        static uint32_t seen = 0xffffffffu;
        uint32_t now = ld32(asp + 0x70) | ld32(ld32(asp + kAspRacer) + kRacerDriveMode) << 1;
        if (now != seen) seen = now, allstar_log(c, "power weapon check", ld32(asp + 0x70));
    }
}
void allstar_power_destroyed(CPUState* c) {  // kept after the race, the logs above read freed memory (crash 2026-11-04)
    if (c->r[0] == g_allstar_asp) g_allstar_asp = 0;
    fn_00584c70_orig(c);
}
void tablet_weapon_press(CPUState* c) {
    uint32_t r0 = c->r[0];
    allstar_log(c, "item button", 0);
    c->r[0] = r0;
    fn_00538d30_orig(c);
}
void tablet_allstar_press(CPUState* c) {
    uint32_t r0 = c->r[0];
    allstar_log(c, "All-Star button, HUD state", ld32(r0 + 0x60));
    c->r[0] = r0;
    fn_0053bcac_orig(c);
}

void weaponpod_check_award_allstar(CPUState* c) {
    uint32_t self = c->r[0], racer = c->r[1];
    uint32_t type = racer ? ld32(racer + kRacerType) : 0;
    if (!racer || ld32(kRaceType) != 1 || (type >= 7 && type <= 9)) {
        fn_00424024_orig(c);  // AI and remote racers: unchanged
        return;
    }
    uint32_t award = 0;
    float cooldown;
    uint32_t w = ld32(self + kPodAwardCooldown);
    std::memcpy(&cooldown, &w, 4);
    if (cooldown < 0) {
        uint32_t a = guest_invoke(c, kGetService, {racer + kRacerServices, kServiceA});
        if (!a || ld32(a + 0x198)) {
            uint32_t asp = guest_invoke(c, kGetService, {racer + kRacerServices, kServiceAllStar});
            // not during an All-Star, and not with one already in a slot (an award there came back when it ended)
            static const bool test_start = std::getenv("SAART_TEST_ALLSTAR") != nullptr;  // Mac bench: the player's All-Star at every item box
            if (test_start && asp && ld32(asp + kAspState) == 1) {
                guest_invoke(c, kAllStarStart, {asp});
                host_log("[allstar] test: started at an item box\n");
            } else if (asp && ld32(asp + kAspState) == 1 && !allstar_slot(c, asp)) {
                float one = 1.0f;
                uint32_t bits;
                std::memcpy(&bits, &one, 4);
                award = guest_invoke(c, kRacerCheckAwardAllStar, {asp, bits});
                if (award) {
                    st32(self + kPodAwardCooldown, ld32(kWeaponPodSetup + 8));
                    g_player_allstar_award = true;  // GetNextWeaponForPlayer returns the All-Star item (below)
                }
            }
        }
    }
    c->r[0] = award;
    c->r[15] = c->r[14];
}
void allstar_set_hud_state(CPUState* c) {
    static uint32_t logged = 0;
    uint32_t want = c->r[1];
    // only the purchase states (2 no stars, 3 can buy, 4 bought stock); 5 (UpdateState_InitTrigger: an All-Star
    // starting) and 6 pass, so an All-Star from an item box keeps its HUD
    if (want >= 2 && want <= 4) c->r[1] = 1;
    if (!(logged & (1u << (want & 31)))) {
        logged |= 1u << (want & 31);
        char b[96];
        std::snprintf(b, sizeof b, "[allstar] HUD state %u -> %u\n", want, c->r[1]);
        host_log(b);
    }
    fn_0057b724_orig(c);
}
void allstar_allowed_to_purchase(CPUState* c) {
    c->r[0] = 0;
    c->r[15] = c->r[14];
}

// Owner, 2026-10-24: no "MORE GAMES" button on the title screen and no "INVITE FRIENDS!" button on the main menu.
// Every visible part is hidden every frame from its screen's Update (SceneManager::HideObject hides one object, not
// its group: hiding only a panel left the icon and label, owner's capture 1196) and taps on its area are ignored.
// Parts from iOSMainFE's OBJS chunk (index {hash, type, offset, 0}; a member's record holds its group's member list):
// - MORE GAMES (title; ciOSTitleScreen::InitForReEntry adds area 0x3e7 on 0xe989a2a1, released -> DoMoreGames):
//   images 0xe989a2a1, 0x0269ddc5, 0xaee59619, text 0x0eae8923 "MORE GAMES".
// - INVITE FRIENDS! (main menu button table, ELF 0x835e38, entries {area, panel, group}: area 0x14e, panel 0xdae509c8,
//   group 0x4b11e477; released 0x14e -> SlMedio::ShowInviteDialog): images 0xdae509c8, 0xbf6c17b8, 0x842c75db, text
//   0x7889ce2b "INVITE FRIENDS!". (First try hid 0x4d338f8e, which is OPTIONS' panel: the table was misread.)
// + the button's group 0xf6e054fc (the parts' list is in its record; PreUpdate keys it): a translucent box stayed
// with only the parts hidden (owner's capture 777), and the button showed for a moment before Update first ran, so
// PreUpdate (ELF 0x49cab0: the screen's build and intro) hides them too.
constexpr uint32_t kMoreGamesParts[] = {0xf6e054fc, 0xe989a2a1, 0x0269ddc5, 0xaee59619, 0x0eae8923};
constexpr uint32_t kMoreGamesArea = 0x3e7;
constexpr uint32_t kInviteParts[] = {0xdae509c8, 0xbf6c17b8, 0x842c75db, 0x7889ce2b};
constexpr uint32_t kInviteArea = 0x14e;
void title_pre_update(CPUState* c) {
    fn_004acab0_orig(c);
    for (uint32_t h : kMoreGamesParts) hide_scene_object(c, h, "MORE GAMES button part (title screen)");
}
// Owner, 2026-12-28: "skip tutorial on first launch". On a new save the title screen (Update, state 0x1a) sends the event "intro" to
// TutorialLite::OnEvent, which starts the tutorial race (returns 1), and after it (0x1b "endtutorialrace", 0x1d) sets the starting rings and
// stars. Here "intro" not seen yet marks the race's events (type 1) and its steps (type 2) seen (event +0x30, written to the save by
// OnSaveProfile; as OnQuitTutorialEvent does) and starts nothing; the title screen (then at 0xd) is sent to 0x1d: the starting rings and
// stars as after the race.
bool g_tutorial_skipped = false;  // (game thread)
void tutorial_event(CPUState* c) {
    static const uint32_t intro = sumohash("intro"), tumbler = sumohash("ciOSFruitMachine");
    // the loading screen's one-time "TUMBLER HELP" pop-up (owner, 2026-12-29: "the tips banner popping up during loading it just freezes the
    // game"): about the slot machine, which our loading screen does not show
    if (c->r[1] == tumbler) {
        c->r[0] = 0;
        c->r[15] = c->r[14];
        return;
    }
    if (c->r[1] != intro) return fn_004a8b2c_orig(c);
    const uint32_t tut = c->r[0], n = ld32(tut + 0x14c), events = ld32(tut + 0x15c);
    bool fresh = false;
    for (uint32_t i = 0; events && i < n; ++i) {
        const uint32_t e = ld32(events + 4 * i);
        if (!e) continue;
        const uint32_t type = ld32(e + 0x24);
        if (ld32(e + 4) == intro && type == 1 && !ld32(e + 0x30)) fresh = true;
    }
    if (!fresh) return fn_004a8b2c_orig(c);
    for (uint32_t i = 0; i < n; ++i)
        if (const uint32_t e = ld32(events + 4 * i))
            if (const uint32_t type = ld32(e + 0x24); type == 1 || type == 2) st32(e + 0x30, 1);
    g_tutorial_skipped = true;
    c->r[0] = 0;
    c->r[15] = c->r[14];
}
constexpr uint32_t kTitleProfile = 0x00a46fec;  // g_ASNProfile
void title_update(CPUState* c) {
    const uint32_t title = c->r[0];
    // Owner, 2026-12-28: "remove the facebook prompt too". The title screen asks (state 6) while the profile's own "asked" bit is clear
    if (const uint32_t prof = ld32(kTitleProfile)) st8(prof + 0x15a4, ld8(prof + 0x15a4) | 1);
    fn_004a92c4_orig(c);
    if (g_tutorial_skipped && ld32(title + 0xc) == 0xd) {
        g_tutorial_skipped = false;
        st32(title + 0xa0, 0x40000000);  // (its one-second wait: over)
        st32(title + 0xc, 0x1d);
        host_log("[tutorial] new save: the tutorial race skipped\n");
    }
    for (uint32_t h : kMoreGamesParts) hide_scene_object(c, h, "MORE GAMES button part (title screen)");
}
void title_area_released(CPUState* c) {
    if (c->r[1] == kMoreGamesArea) {
        c->r[15] = c->r[14];
        return;
    }
    fn_004a7898_orig(c);
}
// ciOSMainMenu::PreUpdate (ELF 0x48edd8): the menu's build / intro, before Update first runs: INVITE showed for a
// moment (owner, 2026-10-24); hidden from here too.
// The main menu's DAILY CHALLENGE bubble is the MOBILE TOUR button (runtime/mobile_tour.cpp; owner, 2026-11-09: keep the
// trophy, no countdown): label 0x5a6dbade -> SAARTPLUS_MOBILE_TOUR ('MOBILE\nTOUR', in iOSMainFE's text table,
// tools/saartplus_build.py), its run-time line 0x3a3989e3 and the '00:00:00 REMAINING' text 0x7e371764 hidden. Taps do
// nothing until the Mobile Tour is unlocked. INVITE FRIENDS stays hidden.
constexpr uint32_t kDailyArea = 0x70, kDailyLabel = 0x5a6dbade;
constexpr uint32_t kDailyHidden[] = {0x3a3989e3, 0x7e371764};
void invite_slot(CPUState* c) {
    mobile_tour_main_menu();
    for (uint32_t h : kInviteParts) hide_scene_object(c, h, "INVITE FRIENDS button part (main menu)");
    for (uint32_t h : kDailyHidden) hide_scene_object(c, h, "daily challenge countdown (main menu)");
    guest_invoke(c, kChangeTextKey, {guest_invoke(c, kGetSceneManager, {}), kDailyLabel, sumohash("SAARTPLUS_MOBILE_TOUR")});
}
void mainmenu_pre_update(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    fn_0049edd8_orig(c);
    invite_slot(c);
    quick_race_menu(c, self);
    autorace_main_menu(c, self);
    c->r[15] = lr;
}
void mainmenu_update(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    fn_0049f438_orig(c);
    invite_slot(c);
    autorace_main_menu(c, self);  // (the interactive phase: PreUpdate runs only while the menu sets up - app 204154 never pressed)
    c->r[15] = lr;
}
// PauseHandler::TouchMenu_AreaReleased: GET MORE RINGS? (areas 0x29 / 0x2a, 'Pause Menu More Rings') and MORE GAMES
// (0x2b / 0x2c, 'Pause Menu More Games') do nothing (owner, 2026-11-09: remove both; drawn invisible by
// tools/saartplus_build.py PAUSE_HIDDEN_GROUPS)
void pause_area_released(CPUState* c) {
    if (c->r[1] >= 0x29 && c->r[1] <= 0x2c) {
        c->r[15] = c->r[14];
        return;
    }
    fn_0051f5a0_orig(c);
}
// Opponent upgrades (owner, 2026-11-09: 'outpacing them significantly even on expert'). Bought upgrades go only to the
// local human: RaceHandler::StartRace (at GO) hands only the player to UpgradeManager::OnRaceStart (which also checks
// Racer::IsLocalHumanPlayer; logs 1109_ai / _ai2: hooks there never saw an opponent). After StartRace every other racer
// (RaceHandler::GetRacer(i), 0 past the last) gets the same stat points by difficulty (g_ASNProfile +0x65c: Easy 0,
// Medium 1 (I), Hard 2 (II), Expert 3 (III)) on acceleration, handling and speed - Racer::ApplyUpgradeStat(racer,
// type 0 / 2 / 3, levels) as the player's Upgrade_VehicleStat_* do; no mods. A racer whose stats still hold what this
// left last time (a restart without a stats reset) is not given them twice. The console's opponent profiles (gentler
// catch-up) come with it (tools/saartplus_build.py console_ai_profiles).
constexpr uint32_t kIsLocalHuman = 0x0042843c, kApplyUpgradeStat = 0x005706ec, kGetRacer = 0x00401048;
std::map<uint32_t, std::array<uint32_t, 3>> g_ai_upgraded;  // racer -> its accel / speed / handling words after ours
void ai_upgrades(CPUState* c) {
    const uint32_t lr = c->r[14];
    fn_0058b094_orig(c);
    const uint32_t level = std::min<uint32_t>(ld32(ld32(0x00a46fec) + 0x65c), 3);  // g_ASNProfile difficulty
    int n = 0;
    for (uint32_t i = 0; i < 16 && level; ++i) {
        const uint32_t racer = guest_invoke(c, kGetRacer, {i});
        if (!racer || guest_invoke(c, kIsLocalHuman, {racer})) continue;
        const uint32_t stats = ld32(racer + 0x20);
        if (!stats) continue;
        const std::array<uint32_t, 3> now = {ld32(stats + 0x1cc), ld32(stats + 0x1d4), ld32(stats + 0x1ec)};
        auto it = g_ai_upgraded.find(racer);
        if (it != g_ai_upgraded.end() && it->second == now) continue;  // still upgraded
        const float v = (float)level;
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        for (uint32_t type : {0u, 2u, 3u}) guest_invoke(c, kApplyUpgradeStat, {racer, type, bits});
        g_ai_upgraded[racer] = {ld32(stats + 0x1cc), ld32(stats + 0x1d4), ld32(stats + 0x1ec)};
        ++n;
    }
    char b[120];
    std::snprintf(b, sizeof b, "[ai] race start: %d opponents +%u upgrade levels on acceleration, handling, speed\n", n, level);
    host_log(b);
    gl_race_started();
    autorace_start_lap(c);
    c->r[15] = lr;
}
// HUD::HUDInstance::OnLapComplete(Racer&) (ELF 0x5187dc): the player's HUD told a lap is done (owner, 2026-11-18: Shinobi's
// skies "still don't change between laps" with the cave-exit trigger point alone). Shinobi's seasons follow it.
void hud_lap_complete(CPUState* c) {
    gl_lap_completed();
    fn_005287dc_orig(c);
}
// ciOSEventSelectWorldTour::Update: the pamphlets screen (Mobile Tour bookkeeping)
void wt_event_select_update(CPUState* c) {
    mobile_tour_event_select();
    fn_00495f00_orig(c);
}
void mainmenu_area_released(CPUState* c) {
    if (c->r[1] == kInviteArea) {
        c->r[15] = c->r[14];
        return;
    }
    if (c->r[1] == kDailyArea) {  // MOBILE TOUR: the bubble's own press, then on as entry 3 (the World Tour pamphlets)
        const uint32_t menu = c->r[0], lr = c->r[14];
        if (!mobile_tour_tap()) {  // locked: the game's locked-mode popup with the Mobile Tour's lines
            mobile_tour_locked_popup(c, menu);
            c->r[15] = lr;
            return;
        }
        quick_race_tap(c);
        st32(menu + 0x20, 3);
        c->r[15] = lr;
        return;
    }
    quick_race_tap(c);
}

// cAndroidGooglePlayHelper::Update (ELF 0x445f2c): runs while the main menu shows the Google+ button.
void googleplay_update(CPUState* c) {
    fn_00455f2c_orig(c);
    hide_scene_object(c, kGooglePlayButton, "Google+ button (main menu)");
}

void charselect_area_released(CPUState* c) {
    char buf[120];
    std::snprintf(buf, sizeof buf, "[select] character screen area %u\n", c->r[1]);
    select_log(buf);
    fn_0049070c_orig(c);
}
void frontend_next_state(CPUState* c) {
    char buf[120];
    std::snprintf(buf, sizeof buf, "[select] NextState from %08x (screen %08x)\n", c->r[14], c->r[0]);
    select_log(buf);
    fn_004908b4_orig(c);
}
void trigger_char_change(CPUState* c) {
    uint32_t self = c->r[0], idx = c->r[1];
    uint32_t eco = ld32(self + 0x8ec + 4 * idx);
    char buf[200];
    std::snprintf(buf, sizeof buf, "[select] TriggerSelectedCharChange(%u, %u) from %08x economy %08x hash %08x bytes8-c %02x %02x %02x %02x %02x\n",
                  idx, c->r[2], c->r[14], eco, eco ? ld32(eco + 4) : 0, eco ? ld8(eco + 8) : 0, eco ? ld8(eco + 9) : 0,
                  eco ? ld8(eco + 10) : 0, eco ? ld8(eco + 11) : 0, eco ? ld8(eco + 12) : 0);
    select_log(buf);
    fn_004bf208_orig(c);
}

}  // namespace
bool pc_vegetation_drawing() { return g_veg_drawing.load(std::memory_order_relaxed); }  // (gl_bridge.h)

uint64_t race_hud_frame() { return g_race_hud_frame.load(); }
uint64_t charselect_silhouette_frame() { return g_charselect_silhouette_frame.load(); }

// SlAudio_Wwise::Init(const SlAudio_WwiseInitParams&) (ELF 0x6a00d4). SAART+ plays the Vita's sound banks: about
// 3.4x mobile's bank bytes, twice the HIRC objects (they live in the default pool) and 48 kHz stereo streams. Bank
// media get a pool of their own size (CAkBankMgr::ProcessDataChunk); the fixed pools set by
// SeAudio_WwiseManager_Platform::OnOpen are raised here, each only from the value expected there:
//   +0x00 0x300000 (3 MB) -> AkPlatformInitSettings lower-engine pool (voices, decoders)
//   +0x30 0x380000 (3.5 MB) -> AkInitSettings.uDefaultPoolSize (sound-engine objects)
//   +0x40 0x680000 (6.5 MB) -> AkDeviceSettings.uIOMemorySize (stream buffers)
void wwise_init(CPUState* c) {
    struct { uint32_t off, was, now; const char* what; } pools[] = {
        {0x00, 0x300000u, 12u << 20, "lower engine"}, {0x30, 0x380000u, 16u << 20, "default"},
        {0x40, 0x680000u, 24u << 20, "stream I/O"}};
    char b[200];
    int n = std::snprintf(b, sizeof b, "[audio] Wwise pools:");
    for (auto& p : pools) {
        uint32_t v = ld32(c->r[0] + p.off);
        if (v == p.was) st32(c->r[0] + p.off, p.now);
        n += std::snprintf(b + n, sizeof b - n, " %s %u KB -> %u KB;", p.what, v >> 10, ld32(c->r[0] + p.off) >> 10);
    }
    std::snprintf(b + n, sizeof b - n, "\n");
    host_log(b);
    fn_006b00d4_orig(c);
}

// SAART+ diagnostic (owner, 2026-11-03: are the Vita's extra voice lines played?). Every bank and streamed file the
// Wwise file package opens (CAkFilePackageLowLevelIO::Open by id and by name, blocking and async), once per file:
// id or name, the requested flags (codec 0 = bank; language-specific) and the result with the entry's size and sector,
// so a log pull can be matched against the Vita and mobile packages offline (Cvo_<racer> banks, their line streams).
// Open(this, id | name, mode, AkFileSystemFlags* {company, codec, param size, param, bool language-specific}, bool& sync,
// AkFileDesc& {i64 size, u32 sector, ...}); AK_Success = 1.
namespace {
std::mutex g_akopen_mu;
std::unordered_map<std::string, uint32_t> g_akopen_seen;
void ak_open_log(CPUState* c, bool by_name, void (*orig)(CPUState*)) {
    const uint32_t flags = c->r[3], desc = ld32(c->r[13] + 4);
    std::string key;
    if (by_name) {
        for (uint32_t a = c->r[1]; a && key.size() < 96; ++a) {
            const char ch = (char)ld8(a);
            if (!ch) break;
            key += ch;
        }
    } else {
        char b[16];
        std::snprintf(b, sizeof b, "%08x", c->r[1]);
        key = b;
    }
    const uint32_t codec = flags ? ld32(flags + 4) : 0xffffffffu;
    const int lang = flags ? ld8(flags + 16) : -1;
    orig(c);
    const uint32_t ok = c->r[0];
    uint32_t n;
    {
        std::lock_guard<std::mutex> lk(g_akopen_mu);
        n = ++g_akopen_seen[key];
    }
    if (n != 1 && n != 10 && n != 100) return;
    char b[200];
    std::snprintf(b, sizeof b, "[akopen] %s %s codec %u lang %d -> %s size %u sector %u (open #%u)\n",
                  by_name ? "name" : "id", key.c_str(), codec, lang, ok == 1 ? "ok" : "FAIL",
                  ok == 1 ? ld32(desc) : 0, ok == 1 ? ld32(desc + 8) : 0, n);
    host_log(b);
}
}  // namespace
void ak_open_id_blocking(CPUState* c) { ak_open_log(c, false, fn_006b0fe4_orig); }
void ak_open_id_async(CPUState* c) { ak_open_log(c, false, fn_006b1350_orig); }
void ak_open_name_blocking(CPUState* c) { ak_open_log(c, true, fn_006b0e74_orig); }
void ak_open_name_async(CPUState* c) { ak_open_log(c, true, fn_006b11e0_orig); }

// Vapour trails (owner, 2026-11-03: with the wider FOV the plane's contrails end in a hard edge at the back): a trail keeps
// at most 20 points, its oldest at full opacity, and its end used to lie off the bottom of the screen. Each frame
// SeInstanceNodeVapourTrail::CollectNodes copies them, newest first, into one of two buffers (this +0x3c0 + 0x1e0 x
// [this +0x784]; count at this + 4 x (0x380 + [this +0x784]); per point: position 16 bytes, opacity at +0x140 + 8 i);
// GenerateVerts builds the ribbon from it. Here the oldest kTrailTaper points are faded to 0 for the ribbon, and put back.
// The material multiplies colour by 3 (gColourMul), so a ribbon stays solid white until its alpha is under a third: a straight fade over 5
// points still read as a cut wherever the end is in view (owner, 2026-11-04, Sky Sanctuary). Longer, on a curve.
// (Trails that vanish mid-flight are the game's: OnPostUpdate scales each new point by (speed - min) / (max - min).)
constexpr uint32_t kTrailTaper = 12;
void vapour_generate_verts(CPUState* c) {
    const uint32_t self = c->r[0], buf = ld32(self + 0x784);
    const uint32_t n = buf < 2 ? ld32(self + 4 * (0x380 + buf)) : 0;
    const uint32_t base = self + 0x3c0 + 0x1e0 * buf;
    uint32_t saved[kTrailTaper], t = 0;
    if (n >= 3 && n <= 20) {
        t = std::min(kTrailTaper, n - 1);
        for (uint32_t j = 0; j < t; ++j) {
            const uint32_t a = base + 0x140 + 8 * (n - 1 - j);
            saved[j] = ld32(a);
            float v;
            std::memcpy(&v, &saved[j], 4);
            // the ribbon's last vertex pair is the second-oldest point's (AddVertPair runs to n - 2): both oldest at 0,
            // rising toward the newer ones
            const float f = j <= 1 ? 0.0f : (float)(j - 1) / (float)(t - 1);
            v *= f * f;
            uint32_t w;
            std::memcpy(&w, &v, 4);
            st32(a, w);
        }
    }
    fn_00501914_orig(c);
    for (uint32_t j = 0; j < t; ++j) st32(base + 0x140 + 8 * (n - 1 - j), saved[j]);
}

// A game bug (owner, 2026-11-04, recordings 12-28-40, 13-20-05: contrails gone in 0.2 s at full speed on Afterburner's first flight, fine on the
// second; also in PC clips). A trail's scene entity (this +0x190) gets a cull sphere of radius 1000 at its node, which stays around the world
// origin, while the ribbon's points are in world space. Past z = -1000, flying away from the origin, the camera faces away from the sphere and
// the frustum test (SlSceneSphereTreeFactory::FrustumTest) drops the whole ribbon: points 20, speed 74, ribbon builds per 0.5 s 60 -> 0.
// Here the sphere (entity +0x18, its slot in the tree: centre, radius) follows the trail's locator (+0x790). Entity flag: this +0x7c bit 1 = added.
void trail_post_update(CPUState* c) {
    const uint32_t self = c->r[0];
    const uint32_t entity = ld32(self + 0x190), sphere = entity && (ld8(self + 0x7c) & 2) ? ld32(entity + 0x18) : 0;
    if (sphere && ld32(self + 0x180)) {
        for (uint32_t k = 0; k < 12; k += 4) st32(sphere + k, ld32(self + 0x790 + k));
    }
    fn_00530c58_orig(c);
}

// g_SeMemorySetup (guest 0x9483a4; ELF 0x9383a4, GOT slot read by SeMemoryManager_Platform::CreateCpuMemory 0x374474):
// word 0 is the size of the one CPU heap the game mallocs at start and sub-allocates everything from, 0x8C00000 =
// 140 MB (the ~142 MB "guest heap" of every soak). SAART+'s 2x menu UI (tools/ui_upscale.py) needs more: the main
// menu's pages alone grow ~27 -> ~110 MB, and the stz load failed (null buffer + offset read by the texture upload:
// bus error at startup, owner 2026-10-23). The guest heap region is 1.5 GB (guest_layout.h).
constexpr uint32_t kSeMemorySetup = 0x009483a4;

// Upgrades bought with a second tap, no prompt (owner, 2026-11-12: "similar to the second tap choosing the character").
// ciOSMenuHelper::TouchMenu_AreaReleased (guest 0x490658): a second tap on the selected tile, not owned but buyable, sets
// its purchase request; ciOSCharacterSelect::Update turns that into the purchase state 5 (stars) / 7 (rings) for an
// upgrade (1 / 3 for a character) with this+0xa8e = 1, and CheckHandlePopupState opens the "buy?" popup; its callback's
// YES sets 6 / 8, which buys (CanAfford... -> Make...Purchase, or the "more currency" popup). Here, before the popup
// handler runs: an upgrade's 5 / 7 goes straight to 6 / 8. Characters keep their prompt. The state is the global the
// handler reads through its GOT slot (guest 0x946c2c: pc-relative base 0x942ee8 + 0x3d44, as the purchase callback).
constexpr uint32_t kCsPopupStateGot = 0x00946c2c;
void cs_check_popup_state(CPUState* c) {
    const uint32_t self = c->r[0], st_addr = ld32(kCsPopupStateGot);
    if (st_addr) {
        const uint32_t st = ld32(st_addr);
        if ((st == 5 || st == 7) && ld8(self + 0xa8e)) {
            st32(st_addr, st + 1);
            st8(self + 0xa8e, 0);
            host_log(std::string("[shop] upgrade bought with the second tap (") + (st == 5 ? "stars" : "rings") + ", no prompt)\n");
        }
    }
    fn_004bf428_orig(c);
}
constexpr uint32_t kGameCpuHeap = 512u << 20;

// Scene folders switched during the race (owner, 2026-11-12: Samba Studios "PC style" - lap 1 the first gorilla's two
// spotlights, lap 2 the second, lap 3 the last; then "do the other tracks": House of the Dead's LapLighting_01 / 02, ...).
// Triggers (TriggerPhantomInstanceNode, per-lap flags at +0x180) switch folders (SeInstanceFolderNode) on and off; a
// node's switch is bit 0 of its flags at +0xc, changed through SeNodeBase::ModifyNodeBaseFlags(set, clear); its name hash
// is at +0x14 (as in the scene file). The track's table (data/hd/saartplus/switch/<folder>.bin, set_switch_groups, sorted
// by hash) gives each such folder and whether it is on at load; the folders met here are remembered and read back each
// time (a restart may set the flags without this call). Run-time lights tagged with a folder (gl_ssao, gles_host) follow it.
constexpr int kMaxSwitch = 256;
std::atomic<int> g_sw_n{0};
uint32_t g_sw_hash[kMaxSwitch];
bool g_sw_load_on[kMaxSwitch];
std::atomic<uint32_t> g_sw_node[kMaxSwitch];
int switch_index(uint32_t h) {
    int lo = 0, hi = g_sw_n.load() - 1;
    while (lo <= hi) {
        const int m = (lo + hi) / 2;
        if (g_sw_hash[m] == h) return m;
        if (g_sw_hash[m] < h) lo = m + 1;
        else hi = m - 1;
    }
    return -1;
}
void modify_node_flags(CPUState* c) {
    const uint32_t self = c->r[0];
    const int g = g_sw_n.load() ? switch_index(ld32(self + 0x14)) : -1;
    if (g < 0) return fn_00347468_orig(c);
    const uint32_t before = ld32(self + 0xc);
    fn_00347468_orig(c);
    const uint32_t after = ld32(self + 0xc);
    g_sw_node[g] = self;
    if ((before ^ after) & 1) {
        // (+ frame and camera - 2026-12-19, owner: Samba's spotlight issue - "the monkey changes once I'm close": a new recording matched
        // to each switch; Lap_1 on at its trigger (-307 -34 332), KongJungle (c2428211) at Audio_Kong_Trigger_EnterJungle (-405 -25 342))
        float cam[3] = {0.0f, 0.0f, 0.0f};
        const bool hc = gl_game_camera(cam);
        char b[200];
        std::snprintf(b, sizeof b, "[switch] folder %08x (%d) switched %s at frame %llu, camera %s%.0f %.0f %.0f\n", g_sw_hash[g], g + 1,
                      after & 1 ? "on" : "off", (unsigned long long)gl_frame_count(), hc ? "" : "(none) ", cam[0], cam[1], cam[2]);
        host_log(b);
    }
}

// Water13Renderable::RenderColour(SlRenderContext&, bool) (ELF 0x403c88; owner, 2026-11-13: quitting to the menu crashed,
// bus error at guest 0): it checks its material ([this+0x78]) once, calls material->vfn 0x134, draws the water (0x413b00, on
// this+0x80), then reads [this+0x78] again for material->vfn 0x138 - the track's unload on the game thread had cleared it
// meanwhile (the PC water's extra GPU work inside that draw widens the window). Here the material is read again and checked
// before the second call. The flagged path ([this+0x1c] bit 0: render-state push / pop around it) stays the game's own.
void water13_render_colour(CPUState* c) {
    const uint32_t self = c->r[0], ctx = c->r[1], lr = c->r[14];
    if ((ld32(self + 0x1c) & 1) != 0) return fn_00413c88_orig(c);
    uint32_t mat = ld32(self + 0x78);
    if (mat) {
        guest_invoke(c, ld32(ld32(mat) + 0x134), {mat, ctx});
        guest_invoke(c, 0x00413b00, {self + 0x80, ctx});
        mat = ld32(self + 0x78);
        if (mat) {
            guest_invoke(c, ld32(ld32(mat) + 0x138), {mat, ctx});
        } else {
            static int n = 0;
            if (n++ < 5) host_log("[water] render colour: material gone during the draw (track unloading) - second call skipped\n");
        }
    }
    c->r[15] = lr;
}

// Water wakes. The game makes a strip behind each boat (WaterTrail; three vertices a row: edge, centre, edge) but the Android build
// never draws it. Until 2026-12-26 it was painted on the water as a textured strip (owner: "Ours kinda look like pngs getting pasted
// onto the water rather than water displacement"); now its rows go to the PC water (gl_pcwater set_wake), which bends the surface by them.
constexpr uint32_t kGotBase = 0x00942ee8u;  // ELF 0x932ee8 (the pc-relative base in these functions) + 0x10000
uint32_t got_entry(uint32_t off) { return ld32(kGotBase + off); }
// The info strip's shopping cart is the Options gear (owner, 2026-11-13: "change the shopping cart icon on the main menu to
// a gear icon (options) that brings you to options"). The strip (iOSMainFE group 0x0ff5bcdb, shared by the menu screens):
// cart picture 0x748015f8 on object 0xb2c56d86, swapped for the OPTIONS button's gear 0x1b61a342 by the build
// (tools/saartplus_build.py SHOP_GEAR); its touch area 3 (hit box 0xa2865989, top right) -> the screen's Finish ->
// ciOSInfoHelper::GoToSubScreen(3) (ELF 0x4b286c), which opened ciOSShopMenu on tab 3. Now it adds ciOSOptions as the main
// menu's own OPTIONS entry does (ciOSMainMenu::Finish case 4: new 0x8c, ciOSOptions::ciOSOptions, AddScene(.., 3)).
// The shop stays reachable from the ring (area 4) and star (area 5) counters.
constexpr uint32_t kOperatorNew = 0x0034fbc0, kOptionsCtor = 0x004a915c, kAddScene = 0x004a8d84;
constexpr uint32_t kOptionsName = 0x008485ff;  // "ciOSOptions" (ELF 0x8385ff)
void info_go_to_sub_screen(CPUState* c) {
    if (c->r[0] != 3) return fn_004c286c_orig(c);
    const uint32_t lr = c->r[14];
    const uint32_t mgr = ld32(got_entry(0x4c18));  // cFrontEndManager
    const uint32_t scene = guest_invoke(c, kOperatorNew, {0x8c});
    guest_invoke(c, kOptionsCtor, {scene});
    guest_invoke(c, kAddScene, {mgr, kOptionsName, scene, 3});
    host_log("[ui] info strip gear: Options opened (was the shop)\n");
    c->r[15] = lr;
}

// Splash checker (owner, 2026-11-17: Dragon Canyon's centipede waves "stop abruptly" when it disappears; Ocean View's fish
// waves ebb). Water13Renderable keeps its splashes (circular / tidal / surface waves) in a list at +0x70: OnAddSplash links
// one, OnRemoveSplash unlinks and deletes it, OnDestroySplashes deletes them all; a tidal wave's PreIntergrate returns 0 at its
// natural end. Logged (first 300 per run, then every 200th): the event, splash pointer and vtable (its class), the tidal wave's
// time / window fields (+0xa0 / +0xb0 / +0xc0 / +0xd0, x of each), and the list length.
std::atomic<uint32_t> g_sp_logged{0}, g_sp_events{0};
std::string splash_info(uint32_t sp) {
    auto f = [](uint32_t a) { float v; uint32_t u = ld32(a); std::memcpy(&v, &u, 4); return v; };
    char b[200];
    std::snprintf(b, sizeof b, "splash %08x vt %08x t %.2f w %.2f %.2f %.2f", sp, sp ? ld32(sp) : 0u, sp ? f(sp + 0xa0) : 0.0f,
                  sp ? f(sp + 0xb0) : 0.0f, sp ? f(sp + 0xc0) : 0.0f, sp ? f(sp + 0xd0) : 0.0f);
    return b;
}
std::string hex32(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%08x", v);
    return b;
}
uint32_t splash_count(uint32_t rend) {
    uint32_t n = 0;
    for (uint32_t s = ld32(rend + 0x70); s && n < 1000; s = ld32(s + 8)) ++n;
    return n;
}
void splash_log(const std::string& m) {
    const uint32_t k = ++g_sp_events;
    if (g_sp_logged < 300 || k % 200 == 0) {
        ++g_sp_logged;
        host_log("[splash] " + std::to_string(loading_now_ms()) + " ms #" + std::to_string(k) + " " + m + "\n");
    }
}
// (second checker build: the whole splash, 0x110 bytes as floats, at its add and every second of its life - which field is
// a tidal wave's strength: matched against its definition, e.g. Shelcoof fire 35 160 300 2 2 200 2 0.5 3 350)
std::string splash_dump(uint32_t sp) {
    std::string m;
    char b[24];
    for (uint32_t o = 0; o < 0x110; o += 4) {
        float v;
        uint32_t u = ld32(sp + o);
        std::memcpy(&v, &u, 4);
        if (o % 16 == 0) std::snprintf(b, sizeof b, " |%02x %g", o, v);
        else std::snprintf(b, sizeof b, " %g", v);
        m += b;
    }
    return m;
}
std::mutex g_sp_mu;
std::map<uint32_t, int64_t> g_sp_dumped;  // tidal splash -> last dump time
void splash_add(CPUState* c) {
    const uint32_t rend = c->r[0], sp = c->r[1];
    fn_00406ca0_orig(c);
    splash_log("add " + splash_info(sp) + " on water " + hex32(rend) + ", now " + std::to_string(splash_count(rend)));
    if (sp) host_log("[splash] dump at add " + hex32(sp) + ":" + splash_dump(sp) + "\n");
}
void splash_remove(CPUState* c) {
    const uint32_t rend = c->r[0], sp = c->r[1];
    splash_log("remove " + splash_info(sp) + " on water " + hex32(rend));
    fn_00406cb0_orig(c);
}
void splash_destroy_all(CPUState* c) {
    const uint32_t rend = c->r[0];
    splash_log("DESTROY ALL on water " + hex32(rend) + ": " + std::to_string(splash_count(rend)) + " splashes");
    fn_00406d00_orig(c);
}
void tidal_preintegrate(CPUState* c) {
    const uint32_t sp = c->r[0];
    {
        const int64_t now = loading_now_ms();
        std::lock_guard<std::mutex> lk(g_sp_mu);
        auto it = g_sp_dumped.find(sp);
        if (it == g_sp_dumped.end() || now - it->second >= 1000) {
            g_sp_dumped[sp] = now;
            host_log("[splash] tidal dump " + hex32(sp) + ":" + splash_dump(sp) + "\n");
        }
    }
    fn_0040b51c_orig(c);
    if (c->r[0] == 0) splash_log("tidal wave ended (PreIntergrate 0) " + splash_info(sp));
}

void trail_build_mesh(CPUState* c) {  // WaterTrail_Platform::BuildMesh(unsigned& verts, unsigned& indices, float*, u16*)
    const uint32_t self = c->r[0], vcp = c->r[1], floats = c->r[3];
    const uint32_t vfirst = ld32(vcp), trail = ld32(self);
    fn_00414898_orig(c);
    const uint32_t vend = ld32(vcp);
    std::vector<pcwater::WakeVertex> out;
    if (vend > vfirst && (vend - vfirst) % 3 == 0 && (vend - vfirst) / 3 <= 4096) {
        // vertex (64 bytes): position xyz + the time it was laid, normal (w: u), tangent along the strip (w: v), colour + alpha.
        // A boat skips over the water: the game's strip is in pieces of a few tenths of a second, each fading in and out (checker,
        // 2026-12-26). All its rows in the order they were laid, the strength kept up across hops shorter than kHop.
        struct Row { uint32_t v; float t, a, w; };
        auto f32 = [](uint32_t a) { float f; const uint32_t u = ld32(a); std::memcpy(&f, &u, 4); return f; };
        std::vector<Row> all, rows;
        for (uint32_t k = vfirst; k < vend; k += 3) {
            const uint32_t v = floats + 64 * k;
            all.push_back({v, f32(v + 12), f32(v + 60), std::hypot(f32(v + 128) - f32(v), f32(v + 136) - f32(v + 8))});
        }
        std::stable_sort(all.begin(), all.end(), [](const Row& x, const Row& y) { return x.t < y.t; });
        for (size_t i = 0; i < all.size(); ++i) {  // (a piece's end rows are pinched together: left out)
            float around = 0.0f;
            for (size_t j = i > 3 ? i - 3 : 0; j < all.size() && j <= i + 3; ++j) around = std::max(around, all[j].w);
            if (all[i].w > 0.5f && all[i].w > 0.6f * around && (rows.empty() || all[i].t - rows.back().t > 0.004f)) rows.push_back(all[i]);
        }
        const size_t n = rows.size();
        constexpr float kHop = 0.35f, kSoft = 0.12f;
        std::vector<float> up(n), a(n);
        for (size_t i = 0; i < n; ++i)  // the strongest within half a hop either way ...
            for (size_t j = 0; j < n; ++j)
                if (std::fabs(rows[j].t - rows[i].t) <= kHop * 0.5f) up[i] = std::max(up[i], rows[j].a);
        for (size_t i = 0; i < n; ++i) {  // ... then averaged, and faded towards real gaps and the old end
            float sum = 0.0f, num = 0.0f, gap = 1e9f;
            for (size_t j = 0; j < n; ++j)
                if (std::fabs(rows[j].t - rows[i].t) <= kHop * 0.5f) sum += up[j], num += 1.0f;
            for (size_t j = 1; j < n; ++j)
                if (rows[j].t - rows[j - 1].t > kHop) gap = std::min(gap, std::min(std::fabs(rows[j].t - rows[i].t), std::fabs(rows[j - 1].t - rows[i].t)));
            gap = std::min(gap, rows[i].t - rows[0].t);
            const float k = std::min(gap / kSoft, 1.0f);
            a[i] = sum / std::max(num, 1.0f) * k * k * (3.0f - 2.0f * k);
        }
        out.resize(n * 3);
        for (size_t r = 0; r < n; ++r) {
            const uint32_t v = rows[r].v;
            const float sx = (f32(v + 128) - f32(v)) / rows[r].w, sz = (f32(v + 136) - f32(v + 8)) / rows[r].w;  // across the strip, first edge to last
            for (uint32_t q = 0; q < 3; ++q) {
                const uint32_t e = v + 64 * q;
                pcwater::WakeVertex& w = out[3 * r + q];
                for (int i = 0; i < 3; ++i) w.pos[i] = f32(e + 4 * i);
                w.time = rows[r].t, w.u = (float)q - 1.0f, w.v = f32(e + 44), w.alpha = a[r], w.side[0] = sx, w.side[1] = sz;
            }
        }
    }
    float now = 0.0f;  // the strips' own clock (WaterTrail::OnUpdateTime's), the one their rows are stamped with
    const uint32_t bits = ld32(got_entry(0x1fdc));
    std::memcpy(&now, &bits, 4);
    pcwater::set_wake(trail, std::move(out), now);
}

// Water wakes, part 2 (owner, 2026-11-13: "Go ahead with wakes"). Nothing on Android makes or feeds a WaterTrail: the PC's
// GameEffectBoat::UpdatePostIntegrate (Android: empty, ELF 0x4ea718) is where a boat's effects run after its physics. Here
// each GameEffectBoat (this +0 = its Racer) gets a WaterTrail (ctor ELF 0x4098d0 with no name: the definition tagged
// 'NoTag'/unnamed; allocated like the trail's own scene object, SlSceneManagerAllocator::ms_tCpuAllocator(size, 16)),
// switched on (+0x9c) while the racer is a boat (Racer +0x9d88 == 2, as GameEffectBoat::Update tests) with its BoatPhysics
// (Racer +0x4f18, read by GameEffectBoat::Update; WaterTrail::Update reads its +0x304 state, +0x2f0 hull points) and fed
// WaterTrail::Update(physics, dt) every step. The trail's material is made on the render thread only if a definition was
// found (WaterTrail::OnCreateTrail checks +0x60). Destroyed with the boat effect (WaterTrail::Destroy queues its own free).
// Checker: '[wake] boat trail' lines (made: definition / material; switched on / off).
std::unordered_map<uint32_t, uint32_t> g_boat_trail;  // GameEffectBoat -> WaterTrail (game thread only)
uint64_t g_boat_feeds = 0;
void boat_post_integrate(CPUState* c) {
    const uint32_t self = c->r[0], dt = c->r[1], lr = c->r[14];
    c->r[15] = lr;
    const uint32_t racer = ld32(self);
    if (!racer) return;
    const uint32_t phys = ld32(racer + 0x4f18);
    const bool boat = ld32(racer + 0x9d88) == 2 && phys != 0;
    auto it = g_boat_trail.find(self);
    if (it == g_boat_trail.end()) {
        if (!boat || !ld32(got_entry(0x153c))) return;  // (no WaterManager: no water simulation on this track)
        const uint32_t mem = guest_invoke(c, ld32(got_entry(0x4a54)), {0x100, 16});
        if (!mem) return;
        for (uint32_t k = 0; k < 0x100; k += 4) st32(mem + k, 0);
        guest_invoke(c, 0x004198d0, {mem, 0});  // WaterTrail::WaterTrail(const char*)
        it = g_boat_trail.emplace(self, mem).first;
        char b[160];
        std::snprintf(b, sizeof b, "[wake] boat trail made for racer %08x: trail %08x, definition %08x, physics %08x\n", racer, mem,
                      ld32(mem + 0x60), phys);
        host_log(b);
    }
    const uint32_t trail = it->second;
    const bool was = ld8(trail + 0x9c) != 0;
    if (boat != was) {
        st8(trail + 0x9c, boat ? 1 : 0);
        char b[140];
        std::snprintf(b, sizeof b, "[wake] boat trail %08x %s (material %08x, %llu feeds so far)\n", trail, boat ? "on" : "off",
                      ld32(trail + 0x74), (unsigned long long)g_boat_feeds);
        host_log(b);
    }
    // WaterTrail::Update copies each of the 4 hull points' water quad vertex (physics +0x2f0 -> +0x90 + 0xe0 k) without a null
    // check (first build: bus error at guest 0 approaching the water, owner 2026-11-13): fed only while all four sit on a
    // water quad and the boat's state (+0x304 -> +0x50) is 0 / 1 (on the water, as GameEffectBoat::Update's spray tests)
    // The trail needs each hull point's Water13QuadVertex (0x50 bytes + the simulation at +0x50). The boats' own query is the
    // group one (Racer::GetWaterProperties2 -> SimulationGroupVisitor), which never copies it (third run, owner 2026-11-13:
    // the buffers we gave stayed zero). The single-point query does (WaterManager::GetWaterProperties(SlVector4, SlSimdFloat,
    // WaterSurfacePropertiesBase*, flags), ELF 0x401850 -> WaterPropertiesQuadVisitor: into the buffer at properties +0x50):
    // run here per hull point at the surface point its own query found (properties +0x10), radius 10 (as WaterManager::Splash),
    // flags 0x100000 (as Racer::GetWaterProperties), into scratch properties of our own - the boat's results stay untouched. Block per boat (kept for the session): 4 quad buffers 0x60, the
    // position 0x10 at +0x180, the scratch properties at +0x190.
    static std::unordered_map<uint32_t, uint32_t> qbuf;  // BoatPhysics -> scratch block
    const uint32_t wm = ld32(got_entry(0x153c));
    uint32_t got_quads = 0;
    if (boat && wm && ld32(phys + 0x2f0)) {
        uint32_t& qb = qbuf[phys];
        if (!qb && (qb = guest_invoke(c, ld32(got_entry(0x4a54)), {0x240, 16})) != 0)
            for (uint32_t k = 0; k < 0x240; k += 4) st32(qb + k, 0);
        const uint32_t h = ld32(phys + 0x2f0);
        for (uint32_t k = 0; qb && k < 4; ++k) {
            const uint32_t props = h + 0x40 + 0xe0 * k, quad = qb + 0x60 * k, pos = qb + 0x180, tmp = qb + 0x190;
            st32(h + 0x90 + 0xe0 * k, 0);  // (the trail reads the boat's +0x90: set below only when this query found it)
            if (!ld32(props + 0x60)) continue;  // its own query found no water
            for (uint32_t w = 0; w < 4; ++w) st32(pos + 4 * w, ld32(props + 0x10 + 4 * w));
            st32(pos + 12, 0x3f800000);
            // a fresh WaterSurfaceProperties(0) (ELF 0x442234: vtable, full query, reset) - not a copy of the boat's: that
            // copy's first word was no vtable (fourth build: bus error in SimulationVisitor::VisitSimulation, guest
            // 0xe59f3080 = an instruction word read as a pointer)
            guest_invoke(c, 0x00452234, {tmp, 0});
            st32(tmp + 0x50, quad), st32(tmp + 0x60, 0), st32(quad + 0x50, 0);
            const uint32_t ten = 0x41200000;
            guest_invoke(c, 0x00411850, {wm, pos, ten, ten, ten, ten, tmp, 0x100000});
            if (ld32(tmp + 0x60) && ld32(quad + 0x50)) st32(h + 0x90 + 0xe0 * k, quad), ++got_quads;
        }
        static int shown = 0;
        if (shown < 6 && got_quads) {
            ++shown;
            char b[300];
            std::snprintf(b, sizeof b, "[wake] boat %08x: %u of 4 quad vertices found; quad[0] sim %08x, words %08x %08x %08x %08x | %08x %08x %08x %08x\n",
                          racer, got_quads, ld32(qb + 0x50), ld32(qb), ld32(qb + 4), ld32(qb + 8), ld32(qb + 12), ld32(qb + 0x10),
                          ld32(qb + 0x14), ld32(qb + 0x18), ld32(qb + 0x1c));
            host_log(b);
        }
    }
    bool on_water = boat && ld32(got_entry(0x153c)) != 0;
    const uint32_t hull = on_water ? ld32(phys + 0x2f0) : 0, st = on_water ? ld32(phys + 0x304) : 0;
    on_water = on_water && hull && st && ld32(st + 0x50) <= 1;
    for (uint32_t k = 0; on_water && k < 4; ++k) on_water = ld32(hull + 0x90 + 0xe0 * k) != 0 && ld32(hull + 0xa0 + 0xe0 * k) != 0;
    static uint64_t skipped = 0;
    if (boat && !on_water && (++skipped == 1 || skipped % 600 == 0))
        host_log("[wake] boat trail not fed (hull points off the water / airborne): " + std::to_string(skipped) + " steps\n");
    // checker, second build (owner 2026-11-13: no crash, no wakes; the trail was never fed): what each boat's test read -
    // low LOD (physics +0x4e8, BoatPhysics::SetLowLod), state (+0x304 -> +0x50), the hull array (+0x2f0) and per point the
    // quad vertex pointer (+0x90 + 0xe0 k) and the word WaterTrail::Update checks next (+0xa0), plus hull[0] +0x80..+0xbc
    static std::unordered_map<uint32_t, int64_t> dumped;
    const int64_t now_s = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (boat && now_s >= dumped[self]) {
        dumped[self] = now_s + 4;
        const uint32_t h = ld32(phys + 0x2f0), sp = ld32(phys + 0x304);
        char b[900];
        int n = std::snprintf(b, sizeof b, "[wake] boat %08x: low LOD %u, state %d, hull %08x, quad / next:", racer, ld32(phys + 0x4e8),
                              sp ? (int)ld32(sp + 0x50) : -1, h);
        for (uint32_t k = 0; h && k < 4; ++k)
            n += std::snprintf(b + n, sizeof b - n, " %08x/%08x", ld32(h + 0x90 + 0xe0 * k), ld32(h + 0xa0 + 0xe0 * k));
        const uint32_t q0 = h ? ld32(h + 0x90) : 0;
        n += std::snprintf(b + n, sizeof b - n, "; quad[0]:");
        for (uint32_t k = 0; q0 && k < 21; ++k) n += std::snprintf(b + n, sizeof b - n, " %08x", ld32(q0 + 4 * k));
        n += std::snprintf(b + n, sizeof b - n, "; fed %llu", (unsigned long long)g_boat_feeds);
        host_log(std::string(b) + "\n");
    }
    if (on_water) ++g_boat_feeds, guest_invoke(c, 0x00412aa4, {trail, phys, dt});  // WaterTrail::Update(BoatPhysics const*, float)
    c->r[15] = lr;
}
// Temple Trouble's whirlpool lamps orbit the vortex (owner, 2026-12-19, "the pulsing lights": the PC's walls cycle red / green / blue;
// the [lightpos] checker showed Red / Green / Blue moving every frame, world position at node + 0x130): SeInstanceLightNode::
// OnUpdatedWorldMatrix hands each lamp's live position to the lamp grid (gles_host gl_moving_lamp - whirlpool lamps only)
void light_world_matrix(CPUState* c) {
    const uint32_t self = c->r[0];
    fn_003c139c_orig(c);
    float p[3];
    for (int k = 0; k < 3; ++k) p[k] = f32_of(ld32(self + 0x130 + 4 * k));
    gl_moving_lamp(self, p);
}

// Quick Race on a test track: the player on pole (owner, 2026-12-20, Galactic Parade's bridges: "put me in first at start" - the leader builds
// them). RaceHandler::Offline_GetGridPos (0x56ad68) gives the local human slot 0 when UpgradeManager::OnUpgradeCheck answers its check
// {racer, 0, type 0x11, result} with a result; else near the back. That check answered yes here; the game's own slot logic places the rest.
void upgrade_check(CPUState* c) {
    const uint32_t ev = c->r[1];
    fn_00618f24_orig(c);
    if (ev && ld32(ev + 8) == 0x11 && quick_race_test_pole()) {
        if (!ld32(ev + 0xc)) host_log("[quickrace] test track: the player starts on pole\n");
        st32(ev + 0xc, 1);
    }
}

// The boats' spray (owner, 2026-12-26: "Spray from the boats needs to be more prominent and the custom characters have almost no spray near their rotors").
// The game has two water jets per boat: +0x10 on the nodes tagged Spray_01 / Spray_02 (kept at the boat effect's +0xbc / +0xc4), +0xc on Exhaust_01. The custom boats
// lost the second when that node became their third rotor (tools/custom_characters/rotor.py), and Amy's spray places (0.42 out) are under the hull between the
// rotors (0.80 out, 0.49 ahead and 0.76 behind the middle). There both jets hang on places of our own, worked out from the spray nodes each step: a node as the jet
// reads one is only its world matrix at +0x100
float ldf(uint32_t a) { const uint32_t u = ld32(a); float f; std::memcpy(&f, &u, 4); return f; }
void stf(uint32_t a, float f) { uint32_t u; std::memcpy(&u, &f, 4); st32(a, u); }
struct BoatJets { uint32_t spray = 0, exhaust = 0, nodes[2] = {0, 0}, block = 0; };
std::unordered_map<uint32_t, BoatJets> g_boat_jets;   // GameEffectBoat ->
std::unordered_map<uint32_t, uint32_t> g_jet_boat;    // a custom boat's jet -> its GameEffectBoat
std::mutex g_jet_mu;
void boat_init(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    fn_00516148_orig(c);
    const uint32_t ret = c->r[0];
    const uint32_t spray = ld32(self + 0x10), exhaust = ld32(self + 0xc), n0 = ld32(self + 0xbc), n1 = ld32(self + 0xc4);
    if (spray && exhaust && n0 && n1 && !ld32(exhaust + 0xd4)) {
        std::lock_guard<std::mutex> lk(g_jet_mu);
        BoatJets& j = g_boat_jets[self];
        if (!j.block && (j.block = guest_invoke(c, ld32(got_entry(0x4a54)), {4 * 0x140, 16})) != 0)
            for (uint32_t k = 0; k < 4 * 0x140; k += 4) st32(j.block + k, 0);
        if (j.block) {
            j.spray = spray, j.exhaust = exhaust, j.nodes[0] = n0, j.nodes[1] = n1;
            for (uint32_t k = 0; k < 2; ++k) st32(spray + 0xd4 + 4 * k, j.block + k * 0x140), st32(exhaust + 0xd4 + 4 * k, j.block + (2 + k) * 0x140);
            g_jet_boat[spray] = g_jet_boat[exhaust] = self;
            host_log("[spray] custom boat: water jets at its four rotors\n");
        }
    }
    c->r[0] = ret, c->r[14] = lr;
}
void jet_places(const BoatJets& j) {
    for (uint32_t k = 0; k < 2; ++k) {
        float m[16];
        for (uint32_t i = 0; i < 16; ++i) m[i] = ldf(j.nodes[k] + 0x100 + 4 * i);
        const float out = k ? 0.38f : -0.38f;
        for (uint32_t front = 0; front < 2; ++front) {
            const uint32_t to = j.block + (front * 2 + k) * 0x140 + 0x100;
            const float ahead = front ? 1.35f : 0.1f;  // (the spray nodes stand 1.15 behind the middle, just behind the rear rotors)
            for (uint32_t i = 0; i < 16; ++i) stf(to + 4 * i, i >= 12 && i < 15 ? m[i] + m[i - 12] * out + m[i - 4] * ahead : m[i]);
        }
    }
}
void jet_update(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    {
        std::lock_guard<std::mutex> lk(g_jet_mu);
        auto b = g_jet_boat.find(self);
        if (b != g_jet_boat.end()) jet_places(g_boat_jets[b->second]);
    }
    fn_004fc778_orig(c);
    // (its drops per second and their size, set anew on every step the jet is on; size left alone while it is off)
    static const float k[2] = {3.0f, 1.8f};
    const uint32_t sys = ld32(self + 0xc8), em = sys ? ld32(sys + 0x160) : 0, list = em ? ld32(em + 0x38) : 0, n = em ? ld32(em + 0x40) : 0;
    // (only values the game has just set: a step it skips leaves the last ones, and multiplying those again and again made a solid white ball)
    static std::unordered_map<uint32_t, uint32_t> done;  // emitter -> the drops per second written here
    for (uint32_t i = 0; list && i < n && i < 8; ++i) {
        const uint32_t e = ld32(list + 4 * i);
        if (!e || !(ldf(e + 0xf4) > 0.0f)) continue;
        uint32_t& last = done[e];
        if (ld32(e + 0xf4) == last) continue;
        stf(e + 0xf4, ldf(e + 0xf4) * k[0]), last = ld32(e + 0xf4);
        for (uint32_t q = 0; q < 4; ++q) stf(e + 0x90 + 4 * q, ldf(e + 0x90 + 4 * q) * k[1]);
    }
    c->r[14] = lr;
}
void boat_destroy(CPUState* c) {
    const uint32_t self = c->r[0], lr = c->r[14];
    {
        std::lock_guard<std::mutex> lk(g_jet_mu);
        auto j = g_boat_jets.find(self);
        if (j != g_boat_jets.end()) g_jet_boat.erase(j->second.spray), g_jet_boat.erase(j->second.exhaust);  // (the block stays for this effect's next race)
    }
    auto it = g_boat_trail.find(self);
    if (it != g_boat_trail.end()) {
        const uint32_t trail = it->second;
        g_boat_trail.erase(it);
        pcwater::set_wake(trail, {}, 0.0f);
        guest_invoke(c, 0x00419810, {trail});  // WaterTrail::Destroy
        host_log("[wake] boat trail destroyed\n");
    }
    c->r[14] = lr;
    fn_005159ec_orig(c);
}

void overrides_install() {
    override_fn_004bf428 = cs_check_popup_state;  // upgrades: second tap buys (no prompt)
    override_fn_00347468 = modify_node_flags;  // folders switched during the race (switch_group_on)
    override_fn_005287dc = hud_lap_complete;
    override_fn_005953a8 = boost_loaded_init;  // Boost Challenge pad lamps (switch_group_on 255)
    override_fn_00596590 = boost_destroy;  // Shinobi's seasons by lap (gles_host gl_lap_completed)
    override_fn_004fa718 = boat_post_integrate;  // water wakes: a WaterTrail per boat
    override_fn_005159ec = boat_destroy;
    override_fn_00516148 = boat_init, override_fn_004fc778 = jet_update;  // the boats' spray
    override_fn_00414898 = trail_build_mesh;  // water wakes: each strip's rows to the PC water
    override_fn_00406ca0 = splash_add, override_fn_00406cb0 = splash_remove;  // splash checker (Dragon Canyon centipede waves)
    override_fn_00406d00 = splash_destroy_all, override_fn_0040b51c = tidal_preintegrate;
    override_fn_00413c88 = water13_render_colour;  // crash fix: track-unload race in the water render
    fast_math_install();  // hand-written SIMD maths helpers (runtime/fast_math.cpp; owner's profile, 2026-11-11)
    // the add-on's file list read in the background now: the first read (the loading screen's picture) parsed it on the
    // game thread, a black moment before the picture (owner, 2026-11-09)
    if (!host_config().addon_file.empty())  // (addon_read opens the zips once; never before the path is set)
        std::thread([] { std::vector<uint8_t> v; addon_read("data/hd/saartplus/tune_build.txt", v); }).detach();
    {
        uint32_t was = ld32(kSeMemorySetup);
        if (was == 0x08C00000u) st32(kSeMemorySetup, kGameCpuHeap);  // only the value expected there
        char b[120];
        std::snprintf(b, sizeof b, "[mem] game CPU heap %u MB -> %u MB\n", was >> 20, ld32(kSeMemorySetup) >> 20);
        host_log(b);
    }
    const HostConfig& cfg = host_config();
    if (cfg.gpu_profile >= 0 || cfg.render_scale > 0 || cfg.aniso > 0)
        override_fn_0034af20 = make_hw_decisions;
    if (cfg.ui_fit) {
        override_fn_003fecb8 = siff_initialise;
        override_fn_0050ae84 = hud_setup_aspect_anchors;
        override_fn_0050ce84 = hud_instance_update;
        override_fn_00542024 = name_tag_update;
    }
    if (cfg.stunt_swipe_fix)
        override_fn_00573cd0 = handle_input_stunt;
    if (cfg.exact_clock)
        override_fn_0037abc8 = exact_elapsed_time;
    if (cfg.fruit_machine_min > 0) {
        override_fn_004ad078 = fruit_machine_update;
        g_usleep_filter = usleep_filter;
    }
    if (cfg.physics_hz > 0) {
        override_fn_007266c8 = physics_time_step;
        override_fn_0070729c = physics_car_setup;
    }
    override_fn_006287b8 = create_track;  // per-track real-time shadow switch
    override_fn_004830b0 = human_update_controls;  // the player is driving (button opacity)
    override_fn_00583d08 = handle_input_brake;  // touch: the drift button drifts while steering
    override_fn_00583f28 = handle_input_drift;
    override_fn_0045bcc4 = control_scheme_init;  // MFi: the game's own iOS controller layout
    override_fn_006aeaf0 = sl_post_event_name;  // SAART+ diagnostics: banner sound repeats
    override_fn_006aeb44 = sl_post_event_id;
    override_fn_007af958 = ak_post_event;
    override_fn_007afb08 = ak_post_event_ext;
    override_fn_005443bc = scoring_queue_string;
    override_fn_0049d404 = fruit_touch_released;  // SAART+: loading screen without the slot machine
    override_fn_004bd26c = difficulty_update;     // SAART+: difficulty screen without the friends' times panel
    override_fn_004bd480 = difficulty_pre_update;
    override_fn_004efb50 = load_track_data;      // SAART+: the loading screen's track, as its data starts loading
    override_fn_0049ce9c = fruit_init_scene;     // SAART+: loading screen title hidden until named
    override_fn_004eb58c = config_add_track;     // SAART+: the loading screen's track, as the race is set up
    override_fn_004a0504 = menu_refresh_tiles;  // SAART+: hidden tile slots stop catching taps
    override_fn_004554c4 = boost_start_exit;  // stuck start boost swirl
    override_fn_004552e4 = boost_start_update;  // the start boost effect only from GO
    override_fn_005365fc = tyre_smoke_start;  // the standing wheels' tyre smoke only from GO
    override_fn_00365b68 = no_forced_nearest;  // HDR skies filtered
    override_fn_006d157c = capsule_render_instances;  // item capsules keep their glass at a distance
    override_fn_006d0204 = vischk_wrap<select_lod>;  // SAART+: highest-detail LOD whenever one is drawn
    override_fn_006d1bd0 = set_material_anim;  // SAART+ guard: material-animation lists without an end (Casino Park hang)
    override_fn_006d4e70 = segment_render;  // SAART+ guard: segments with an implausible instance count / sector list
    override_fn_006d471c = segment_begin_draw;  // SAART+: skip (and log) skinned draws without a valid dynamic buffer
    override_fn_004a04d0 = menu_setup_tile_obj;
    override_fn_00490658 = menu_area_released;  // SAART+ diagnostics (logging only)
    override_fn_0049070c = charselect_area_released;
    override_fn_00499490 = charselect_reset_ads;  // SAART+: no "GET FREE RINGS?" ad button on the character select
    override_fn_004bf9c8 = charselect_update;
    override_fn_00455f2c = googleplay_update;  // SAART+: Google+ button hidden
    override_fn_004c8a20 = charselect_pre_update;
    override_fn_004bfff4 = economy_info_by_hash;
    override_fn_00678708 = take_dragon_snapshot;
    override_fn_00594718 = racer_update;
    override_fn_00507ebc = race_restart_enter;
    override_fn_0040149c = trigger_phantom_update;
    override_fn_0058b094 = race_start;
    override_fn_005843d0 = flight_stick;
    override_fn_006d2088 = cmd_render_segment;
    override_fn_003c139c = light_world_matrix;
    override_fn_00618f24 = upgrade_check;  // (Quick Race test track: pole start)  // (Temple Trouble whirlpool lamps: live positions)
    override_fn_006e54d4 = plane_drift_forces;
    override_fn_005758ac = racer_post_rumble;
    override_fn_00583b00 = handle_input_accel;
    override_fn_0062dd2c = controller_mode;
    override_fn_0035b174 = input_callback_check;
    override_fn_0055be0c = motionfx_stop_rumbling;
    override_fn_0049f7f0 = charselect_setup_tiles;  // SAART+: locked characters' tiles as black silhouettes
    override_fn_004bf1bc = charselect_show_details;  // SAART+: locked character: name "???", racer drawn black
    override_fn_004bb2a8 = charselect_character_loaded;  // SAART+: the silhouette switches with the model on screen
    override_fn_004a8b2c = tutorial_event;          // SAART+: no tutorial race on a new save
    override_fn_004a92c4 = title_update;            // SAART+: no MORE GAMES button
    override_fn_004acab0 = title_pre_update;
    override_fn_004a7898 = title_area_released;
    override_fn_0049f438 = mainmenu_update;         // SAART+: no INVITE FRIENDS button
    override_fn_004c286c = info_go_to_sub_screen;   // SAART+: the info strip's cart is the Options gear
    override_fn_0049edd8 = mainmenu_pre_update;
    override_fn_004c03c8 = mainmenu_area_released;
    override_fn_006066d4 = gp_tournament_init;      // SAART+ diagnostics: Grand Prix end
    override_fn_004b1fe4 = gp_podium_preupdate;
    override_fn_004ab238 = back_from_game_preupdate;
    override_fn_006217e4 = resource_is_loading;
    override_fn_006d062c = vischk_wrap<no_sector_visibility<fn_006d062c_orig>>;  // SAART+: no sector culling (see no_sector_visibility)
    override_fn_006d1148 = vischk_wrap<no_sector_visibility<fn_006d1148_orig>>;
    override_fn_006d4884 = kick_draw;  // 32-bit model indices
    override_fn_006d09f4 = vischk_wrap<fn_006d09f4_orig>;  // [vischk] checker
    override_fn_005a00b0 = hand_of_god_update;
    override_fn_0057b418 = request_respot;  // (hand_of_god_update: when and where it respotted)
    camground::install();
    results_swipe::install();
    trailer::install();  // (after request_respot: it hands on to it)
    if (override_fn_0039a638) g_cull_inner = override_fn_0039a638;
    override_fn_0039a638 = ryo_cull_sphere;  // SAART+: Ryo's cull spheres (SlSceneEntity::UpdateCullSphere)
    override_fn_006d03a8 = vischk_wrap<fn_006d03a8_orig>;
    override_fn_006d0520 = vischk_wrap<fn_006d0520_orig>;
    override_fn_006d0f54 = vischk_wrap<no_sector_visibility<fn_006d0f54_orig>>;
    override_fn_006d0d60 = setup_instances_pvs;
    override_fn_0050f0e0 = boost_effect_update;  // SAART+: speed lines from the start of a boost
    override_fn_00414500 = water_post_update;  // SAART+: the water end-of-frame wait timed (the PC environment hang)
    override_fn_006e43b0 = plane_turn_scaled<fn_006e43b0_orig>;  // SAART+: plane yaw at faster physics (as at 1/30)
    override_fn_006e4484 = plane_turn_scaled<fn_006e4484_orig>;  // SAART+: plane pitch
    override_fn_003681b8 = temp_alloc_init;  // SAART+: render temp buffers x3 (see temp_alloc_init)
    override_fn_00361f70 = temp_alloc;
    // (water fill diagnostics water_fill_all / water_instance_fill / water_update_fill: done - the fill is complete at load;
    // not installed, owner 2026-10-27: the water stopped flowing in the build that had them)
    override_fn_004c6668 = ai_useable_all_characters;  // SAART+: opponents from unlocked racers (and Eggman)
    override_fn_006f362c = camera_update_fov;   // SAART+: wider field of view (HostConfig::fov_scale)
    override_fn_004930c4 = start_boost_level;    // SAART+: a free top-level boost start every race
    override_fn_004930f0 = start_boost_consume;
    override_fn_00424024 = weaponpod_check_award_allstar;
    override_fn_00424110 = weaponpod_next_weapon;
    override_fn_006b00d4 = wwise_init;  // SAART+: Vita audio, larger Wwise pools
    override_fn_005771bc = racer_update_car_setup;
    override_fn_0057c484 = racer_update_vehicle_setups;  // SAART+: race-start hitch, one racer's setup rebuild per 2 frames
    override_fn_00530c58 = trail_post_update;  // SAART+: contrails' cull sphere follows them
    override_fn_00501914 = vapour_generate_verts;  // SAART+: contrails taper at their oldest end
    override_fn_006b0fe4 = ak_open_id_blocking;  // SAART+ diagnostic: Wwise files opened ([akopen])
    override_fn_006b1350 = ak_open_id_async;
    override_fn_006b0e74 = ak_open_name_blocking;
    override_fn_006b11e0 = ak_open_name_async;
    override_fn_00543894 = hud_change_weapon_texture;  // SAART+: All-Star item icon  // SAART+: item boxes give the player the All-Star again
    override_fn_0057b724 = allstar_set_hud_state;          // SAART+: no "spend 1 star" All-Star button in races
    override_fn_0057b668 = allstar_allowed_to_purchase;
    override_fn_0057b7c0 = allstar_init_trigger;
    override_fn_0057d10c = allstar_pending_weapon;
    override_fn_00538d30 = tablet_weapon_press;
    override_fn_0053bcac = tablet_allstar_press;
    override_fn_00584c70 = allstar_power_destroyed;
    override_fn_004908b4 = frontend_next_state;
    override_fn_004bf208 = trigger_char_change;
    settings_screen_install();
    quick_race_install();
    autorace_install();
    mobile_tour_install();
    // Diagnostic: Mobile Tour bookkeeping disabled while isolating startup crash.
    override_fn_0051f5a0 = pause_area_released;     // SAART+: no GET MORE RINGS / MORE GAMES on the pause menu
    override_fn_0058b094 = ai_upgrades;             // SAART+: opponents upgraded by difficulty
}

void set_switch_groups(const std::vector<std::pair<uint32_t, bool>>& t) {
    g_sw_n = 0;  // (read without a lock: entries are written before the count)
    const int n = (int)std::min<size_t>(t.size(), kMaxSwitch);
    for (int i = 0; i < n; ++i) g_sw_hash[i] = t[(size_t)i].first, g_sw_load_on[i] = t[(size_t)i].second, g_sw_node[i] = 0;
    g_sw_n = n;
}

// A Boost Challenge game type running (owner, 2026-11-19: Seasonal Shrines' purple PC lamp lights a pad only that mode has):
// Race_GameTypeBoostChallenge::LoadedInit (ELF 0x5853a8) on, its destructor (0x586590) off. Lamp group 255 follows it.
std::atomic<bool> g_boost_mode{false};
void boost_loaded_init(CPUState* c) {
    if (!g_boost_mode.exchange(true)) host_log("[boost] Boost Challenge game type: its pad lamps on\n");
    fn_005953a8_orig(c);
}
void boost_destroy(CPUState* c) {
    if (g_boost_mode.exchange(false)) host_log("[boost] Boost Challenge game type gone: its pad lamps off\n");
    fn_00596590_orig(c);
}
bool switch_group_on(int group) {
    if (group >= 252 && group <= 254) return gl_season() == group - 252;  // (Seasonal Shrines' lamp sets: saartplus_build SEASON_LAMP_FOLDERS)
    if (group == 255) return g_boost_mode.load();  // (tools/saartplus_build.py BOOST_ONLY_LAMPS)
    const int i = group - 1;
    if (i < 0 || i >= g_sw_n.load()) return true;
    const uint32_t n = g_sw_node[i].load();
    if (n && ld32(n + 0x14) == g_sw_hash[i]) return (ld32(n + 0xc) & 1) != 0;
    return g_sw_load_on[i];
}

bool gl_player_flying() { return gl_frame_count() - g_player_fly_frame.load() < 10; }  // (ios_input: inverted pitch)
}  // namespace guest
