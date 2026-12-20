// SPDX-License-Identifier: GPL-3.0-only
// What the hands and ears would get while aiming: levels, clipping, sides, silence afterwards. Plays nothing.
// aim_render FOLDER_WITH_PHONON_AND_HAPTIC_VISION; writes aim_render.txt
#include <cstdio>

#include "../src/touch.cpp"
#include "sound/spatial_sound.h"
using namespace re2a;
namespace re2a::settings { int get(Which) { return 10; } }

static FILE* out;
static int failed = 0;
#define CHECK(x) ((x) ? (void)0 : (void)(++failed, std::fprintf(out, "FAIL line %d: %s\n", __LINE__, #x)))
struct Level { double left = 0, right = 0; float peak = 0; };
static decltype(&hv_render) render_hands;
static Level hands(float seconds, const touch::Texture* t = nullptr) {
    Level l;
    const int blocks = static_cast<int>(seconds * 100);
    for (int b = 0; b < blocks; ++b) {
        if (t) touch::texture(*t);
        float s[960] = {};
        render_hands(s, 480);
        for (int i = 0; i < 480; ++i) l.left += s[2 * i] * s[2 * i], l.right += s[2 * i + 1] * s[2 * i + 1], l.peak = std::max({l.peak, std::fabs(s[2 * i]), std::fabs(s[2 * i + 1])});
    }
    l.left = std::sqrt(l.left / (blocks * 480)), l.right = std::sqrt(l.right / (blocks * 480));
    return l;
}
static Level ears(int blocks, float strength, float hz, float right, float up, bool in_3d, bool go_on = true) {
    Level l;
    for (int b = 0; b < blocks; ++b) {
        if (go_on) spatial::set_hum(hz, strength, right, up, right > 0 ? 0.8f : right < 0 ? 0.2f : 0.5f, in_3d);
        float s[2 * spatial::kFrames] = {};
        spatial::render(s);
        for (int i = 0; i < spatial::kFrames; ++i) l.left += s[2 * i] * s[2 * i], l.right += s[2 * i + 1] * s[2 * i + 1], l.peak = std::max({l.peak, std::fabs(s[2 * i]), std::fabs(s[2 * i + 1])});
    }
    l.left = std::sqrt(l.left / (blocks * spatial::kFrames)), l.right = std::sqrt(l.right / (blocks * spatial::kFrames));
    return l;
}
static void tell(const char* what, const Level& l) { std::fprintf(out, "%-34s left %.3f right %.3f peak %.2f\n", what, l.left, l.right, l.peak); }

int wmain(int, wchar_t** argv) {
    out = std::fopen("aim_render.txt", "w");
    touch::start(argv[1]);
    if (!touch::g_library || !spatial::start(argv[1])) { std::fputs("libraries missing\n", out); return 1; }
    render_hands = reinterpret_cast<decltype(render_hands)>(reinterpret_cast<void*>(GetProcAddress(touch::g_library, "hv_render")));
    float first[2];
    render_hands(first, 1);
    touch::g_started = true, touch::g_hv.ready = [] { return 1; };
    const touch::Texture air{1, 250, 12, 0, 0, 1}, grit{0, 120, 100, 0.8f, 0, 0.5f}, ticks{0, 120, 100, 0.8f, 0.7f, 0.5f}, still{0, 120, 100, 0.4f, 0.35f, 0.5f}, none{};
    hands(0.3f, &air);
    Level l = hands(3, &air); tell("air, full, to the right", l); CHECK(l.right > 0.15 && l.left < 0.1 * l.right);
    hands(0.3f, &grit);
    l = hands(3, &grit); tell("grit", l); const double sand = l.left; CHECK(sand > 0.05 && std::abs(l.left - l.right) < 0.02);
    hands(0.3f, &ticks);
    l = hands(3, &ticks); tell("grit and ticks", l); CHECK(l.left > sand && l.peak <= 1);
    hands(0.3f, &still);
    l = hands(3, &still); tell("grit and ticks, holding still", l);
    hands(0.6f, &none); Sleep(450); touch::texture(none); hands(0.2f);
    l = hands(0.5f); tell("afterwards", l); CHECK(l.peak == 0 && !touch::g_texture);
    const auto one = [&](const char* name, void (*f)()) { f(); l = hands(0.3f); tell(name, l); CHECK(l.peak > 0.2); };
    one("click", touch::click), one("unclick", touch::unclick), one("double tick", touch::double_tick), one("double knock", touch::double_knock);
    touch::brush(0); l = hands(0.12f); Sleep(130); touch::on_frame(); hands(0.5f); tell("brush, left", l); CHECK(l.left > 0.03 && l.right < 0.1 * l.left);
    l = hands(0.3f); CHECK(l.peak < 0.001);

    for (const bool in_3d : {true, false}) {
        ears(30, 0.35f, 220, 12, 0, in_3d);
        l = ears(100, 0.35f, 220, 12, 0, in_3d); tell(in_3d ? "hum 3D, 12 degrees right" : "hum plain, right", l); const double to_right = l.right / l.left; CHECK(l.peak < 0.9);
        ears(30, 0.35f, 220, -12, 0, in_3d);
        l = ears(100, 0.35f, 220, -12, 0, in_3d); tell(in_3d ? "hum 3D, 12 degrees left" : "hum plain, left", l); CHECK(to_right > 1.1 * l.right / l.left);  // in 3D much of the side lies in the timing
        l = ears(20, 0, 220, 0, 0, in_3d, false);
        ears(80, 0, 220, 0, 0, in_3d, false);
        l = ears(10, 0, 220, 0, 0, in_3d, false); CHECK(l.peak == 0);  // nothing set for a while: it ends by itself
    }
    std::fputs(failed ? "aim_render: FAILED\n" : "aim_render: all passed\n", out);
    std::fclose(out);
    return failed != 0;
}
