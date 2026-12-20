// SPDX-License-Identifier: GPL-3.0-only
#include "aim_touch.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <vector>

#include "aim_feel.h"
#include "enemies.h"
#include "game.h"
#include "log.h"
#include "pad_input.h"
#include "settings.h"
#include "sound/audio.h"
#include "sound/spatial_sound.h"
#include "speech.h"
#include "touch.h"

namespace re2a::aim_touch {
namespace {
using game::Object;

// ---- the game's own rumble ------------------------------------------------------------------------------------
// Ordinary rumble silences the fine motors. While the player plays it is held back; in scenes it goes through.
std::atomic<bool> g_hold_back = false;
std::atomic<int> g_held = 0, g_passed = 0;

int before_rumble(int, void**, REFrameworkTypeDefinitionHandle*, unsigned long long) {
    if (g_hold_back) { ++g_held; return REFRAMEWORK_HOOK_SKIP_ORIGINAL; }
    ++g_passed;
    return REFRAMEWORK_HOOK_CALL_ORIGINAL;
}
void nothing(void**, REFrameworkTypeDefinitionHandle, unsigned long long) {}

void watch_rumble(bool playing, uint32_t now) {
    g_hold_back = playing && touch::on() && !settings::get(settings::GameRumble);
    static bool was_back = false;
    static int passed_before = 0;
    if (reframework::InvokeRet out; g_hold_back && !was_back) {
        game::call(game::singleton("app.ropeway.VibrationManager"), "requestStop", out);  // what is left of a scene
        touch::wake_motors();
    }
    was_back = g_hold_back;
    static uint32_t next = 0;
    if (static_cast<int32_t>(now - next) < 0) return;
    next = now + 10000;
    if (g_held || g_passed != passed_before) log_write("rumble: %d held back, %d let through so far", g_held.load(), g_passed.load());
    g_held = 0, passed_before = g_passed;
}

// ---- turning the pad ------------------------------------------------------------------------------------------
// The game can add an angle to its camera. In which unit and direction is measured with the first small turns: each axis
// starts as radians, so that a wrong guess moves too little and never too much.
struct Axis {
    const char* name;
    double scale = 1, asked = 0, got = 0;
    int tries = 0;
    bool known = false, off = false;
    void learn(double seen) {
        if (known || off) return;
        got += seen;
        if (std::abs(asked) < 0.06) return;
        const double ratio = got / asked, size = std::abs(ratio);
        if (size > 0.3 && size < 3) known = true;
        else if (size > 0.005 && size < 0.06) scale *= 57.29578, known = true;
        if (known && ratio < 0) scale = -scale;
        log_write("gyro: %s asked %.4f, camera turned %.4f, scale now %.2f%s", name, asked, got, scale, known ? "" : ", not clear yet");
        if (!known && ++tries == 8) off = true, log_write("gyro: %s stays off, the camera does not follow", name);
        asked = got = 0;
    }
};

void turn_with_pad(bool aiming) {
    static Axis right{"sideways"}, up{"up and down"};
    static bool was_aiming = false;
    static float yaw_before = 0, pitch_before = 0;
    static double asked_right = 0, asked_up = 0;
    Object* cameras = game::singleton("app.ropeway.camera.CameraSystem");
    game::Vec3 look;
    if (!aiming || !settings::get(settings::GyroAiming) || !settings::get(settings::GyroSpeed) || !game::get_vec3(cameras, "get_CameraDirection", look)) { was_aiming = false; return; }
    const float yaw = std::atan2(look.x, look.z), pitch = std::atan2(look.y, std::hypot(look.x, look.z));
    if (!was_aiming) touch::forget_turn(), asked_right = asked_up = 0;
    else {
        // Only what nobody else turned tells something about the scale.
        reframework::InvokeRet axis;
        float stick[2] = {1, 1};
        if (game::call(game::get(game::singleton("app.ropeway.InputSystem"), "get_ActiveUserDevice"), "get_AxisR", axis)) memcpy(stick, axis.bytes.data(), sizeof stick);
        if (std::hypot(stick[0], stick[1]) < 0.1f) {
            if (asked_right != 0) right.asked += asked_right, right.learn(-std::remainder(yaw - yaw_before, 6.2831853f));  // yaw grows to the left
            if (asked_up != 0) up.asked += asked_up, up.learn(pitch - pitch_before);
        }
    }
    was_aiming = true, yaw_before = yaw, pitch_before = pitch, asked_right = asked_up = 0;
    float to_right = 0, to_up = 0;
    if (!touch::turned(to_right, to_up)) return;
    const double speed = 0.3 * settings::get(settings::GyroSpeed) / 57.29578;
    if (std::abs(to_right) > 0.0005f && !right.off) asked_right = to_right * speed;
    if (std::abs(to_up) > 0.0005f && !up.off) asked_up = to_up * speed;
    if (asked_right == 0 && asked_up == 0) return;
    static auto* add = reframework::API::get()->tdb()->find_method("app.ropeway.camera.CameraSystem", "addAnglePlayerCamera");
    static auto* turn = add ? add->get_function<void (*)(void*, void*, float, float)>() : nullptr;
    static bool told = false;
    if (!told) told = true, log_write("gyro: way to turn the camera %s", turn ? "found" : "NOT FOUND");
    if (turn && cameras) turn(reframework::API::get()->get_vm_context(), cameras, static_cast<float>(asked_right * right.scale), static_cast<float>(asked_up * up.scale));
}

// Sticky sights, accepted by the user as "a fair middle ground": no turning by itself, only slower near an enemy.
void slow_down(std::optional<float> edge, bool on_point, uint32_t now) {
    static uint32_t since = 0, before = 0;
    static float yaw_before = 0, turned = 0, pushed = 0;
    if (!settings::get(settings::StickySights)) edge.reset();
    const float most = edge ? heartbeat::stick_limit(*edge, on_point, settings::sticky_strength()) : 1;
    if (most < 1) pad_input::limit_look(most);
    // For the log: how fast the sights really went on an enemy with the stick pushed far.
    game::Vec3 look;
    const bool on_it = edge && *edge <= 0 && game::get_vec3(game::singleton("app.ropeway.camera.CameraSystem"), "get_CameraDirection", look);
    const float yaw = on_it ? std::atan2(look.x, look.z) : 0;
    if (on_it && since) {
        reframework::InvokeRet axis;
        float stick[2] = {};
        if (game::call(game::get(game::singleton("app.ropeway.InputSystem"), "get_ActiveUserDevice"), "get_AxisR", axis)) memcpy(stick, axis.bytes.data(), sizeof stick);
        if (std::abs(stick[0]) > 0.8f) turned += std::abs(std::remainder(yaw - yaw_before, 6.2831853f)) * 57.29578f, pushed += now - before;
    }
    if (on_it && !since) since = now, turned = pushed = 0;
    if (!on_it && since) {
        log_write("sticky sights: on an enemy for %u ms%s", now - since, pushed > 0 ? (", stick pushed far: " + std::to_string(static_cast<int>(turned / pushed * 1000)) + " degrees a second").c_str() : "");
        since = 0;
    }
    yaw_before = yaw, before = now;
}
}  // namespace

void start() {
    for (const char* method : {"requestVibrationSS", "requestVibrationS", "requestVibrationM", "requestVibrationL", "requestAdd", "requestUpdate", "requestByClipEditor"}) {
        auto* at = reframework::API::get()->tdb()->find_method("app.ropeway.VibrationManager", method);
        const bool ok = at && at->get_function_raw();
        if (ok) at->add_hook(before_rumble, nothing, false);
        log_write("rumble: hook %s %s", method, ok ? "set" : "NOT FOUND");
    }
}

void lead_aim(bool playing, bool aiming, uint32_t now);

void on_frame() {
    touch::on_frame();
    const uint32_t now = GetTickCount();
    Object* flow = game::singleton("app.ropeway.gamemastering.MainFlowManager");
    Object* player = game::get(game::singleton("app.ropeway.PlayerManager"), "get_CurrentPlayerCondition");
    const bool playing = player && game::get_bool(flow, "get_IsInGameNotPause", false) && !game::get_bool(player, "get_IsEvent", false);
    watch_rumble(playing, now);
    const bool aiming = playing && (game::get_bool(player, "get_IsHold", false) || game::get_bool(player, "get_IsHoldStart", false));
    turn_with_pad(aiming);
    lead_aim(playing, aiming, now);
}

namespace {
// A short sound in the middle, beside the same click in the hands. at: seconds after the first.
struct Tap { float hz, fade, strength, at; };
void sound(std::initializer_list<Tap> taps) {
    const float volume = settings::get(settings::EnemyVolume) / 10.0f * 0.5f;
    if (volume <= 0 || !settings::get(settings::HeightHum)) return;
    float end = 0;
    for (const Tap& t : taps) end = std::max(end, t.at + 6 * t.fade);
    std::vector<float> both(2 * static_cast<size_t>(end * kSampleRate + 1));
    for (const Tap& t : taps)
        for (size_t i = static_cast<size_t>(t.at * kSampleRate), n = 0; i < both.size() / 2; ++i, ++n) {
            const float s = n / static_cast<float>(kSampleRate), v = volume * t.strength * std::min(1.0f, s / 0.001f) * std::exp(-s / t.fade) * std::sin(6.2831853f * t.hz * s);
            both[2 * i] += v, both[2 * i + 1] += v;
        }
    audio::play(std::move(both));
}

void feel_edge(aim_feel::Edge edge, bool hands) {
    using aim_feel::Edge;
    switch (edge) {
    case Edge::body: if (hands) touch::click(); sound({{1900, 0.003f, 0.8f, 0}, {620, 0.012f, 0.6f, 0.012f}}); break;
    case Edge::off_body: if (hands) touch::unclick(); sound({{620, 0.008f, 0.3f, 0}, {1500, 0.003f, 0.25f, 0.06f}}); break;
    case Edge::point: if (hands) touch::double_tick(); sound({{1900, 0.003f, 0.5f, 0}, {1900, 0.003f, 0.5f, 0.11f}}); break;
    case Edge::other: if (hands) touch::double_knock(); break;
    case Edge::none: break;
    }
}

uint32_t g_show_until = 0;  // in the options: the hum as it would be to the right, for a moment
void hum(aim_feel::Feel f) {
    if (static_cast<int32_t>(GetTickCount() - g_show_until) < 0) f.hum = 1, f.hum_hz = 220, f.right = 12, f.up = 0, f.side = 0.8f;
    const int kind = settings::get(settings::HeightHum);
    const float strength = kind ? f.hum * settings::get(settings::EnemyVolume) / 10.0f * (kind == settings::Hum3D ? 0.5f : 0.35f) : 0;
    static bool was_on = false;
    if (strength > 0 || was_on) spatial::set_hum(f.hum_hz, strength, f.right, f.up, 0.5f + 0.6f * (f.side - 0.5f), kind == settings::Hum3D);
    if (strength > 0 && !was_on) audio::wake();
    was_on = strength > 0;
}

// The heartbeat, for those who choose it.
void heart(const std::optional<heartbeat::Aim>& way, uint32_t now) {
    static uint32_t next = 0, last = 0;
    static bool was_locked = false;
    if (!way) { was_locked = false; if (static_cast<int32_t>(now - next) > 0) next = now; return; }
    const heartbeat::Beat b = heartbeat::beat(*way);
    if (b.locked && !was_locked) next = now;                                            // at once
    was_locked = b.locked;
    if (static_cast<int32_t>(now - next) < 0 && now - last < b.pause) return;           // warmer meanwhile: sooner than planned
    touch::beat(b.strength, b.side, b.hz, b.locked || b.pause < 450);
    last = now, next = now + b.pause;
}
}  // namespace

void lead_aim(bool playing, bool aiming, uint32_t now) {
    static uint32_t quiet_until = 0;
    // Behind the player it is on the side that is nearer to turn to. The rest waits, or the two run together.
    const auto side = [](const enemies::Change& c) { return std::clamp(0.5f + 0.5f * std::sin(c.right / 57.29578f), 0.0f, 1.0f); };
    const auto strength = [](const enemies::Change& c) { return 1.3f - 0.8f * std::clamp((c.away - 2) / 13, 0.0f, 1.0f); };
    const auto fall = enemies::take_fall(), rise = enemies::take_rise();
    if (rise && playing && settings::get(settings::RiseScrape)) touch::scrape(strength(*rise), side(*rise)), quiet_until = now + 500;
    if (fall && playing && settings::get(settings::FallThud)) touch::thud(strength(*fall), side(*fall)), quiet_until = now + 350;

    static aim_feel::Feeler feeler;
    static aim_feel::Feel feel;
    static std::optional<heartbeat::Aim> way;
    static uint32_t look_at = 0, aimed_at = 0;
    static int looks = 0, near_by = 0, on_body = 0, on_point = 0, clicks = 0, crowd = 0;  // for the log
    const int kind = settings::get(settings::AimFeel);
    if (!aiming) {
        if (looks) log_write("aim: %u ms, %d looks, enemy near in %d, on the body in %d, on the chosen part in %d, %d clicks, up to %d enemies", now - aimed_at, looks, near_by, on_body, on_point, clicks, crowd);
        looks = near_by = on_body = on_point = clicks = crowd = 0;
        feeler.forget(), feel = {}, way.reset(), look_at = aimed_at = now;
        touch::texture({}), hum(feel), heart(way, now), slow_down({}, false, now);
        return;
    }
    aim_feel::Edge edge = aim_feel::Edge::none;
    if (static_cast<int32_t>(now - look_at) >= 0) {
        look_at = now + 30;
        const auto targets = enemies::sights(now);
        const aim_feel::Target* chosen = feeler.choose(targets);
        way = chosen ? enemies::aim(*chosen, settings::get(settings::AimTarget)) : std::nullopt;
        feel = feeler.step(targets, chosen, way, now), edge = feel.edge;
        ++looks, near_by += feel.id != nullptr, on_body += feel.on_body, on_point += feel.on_point, clicks += edge != aim_feel::Edge::none, crowd = std::max(crowd, static_cast<int>(targets.size()));
        if (edge != aim_feel::Edge::none) {
            constexpr const char* kNames[] = {"", "onto the body", "off the body", "onto the chosen part", "onto another enemy"};
            log_write("aim: %s, chosen part %.1f degrees right, %.1f up", kNames[static_cast<int>(edge)], way ? way->right : 0, way ? way->up : 0);
        }
        if (feel.brush && kind == settings::Textures) touch::brush(*feel.brush);
    }
    if (feel.id) enemies::hush(now);
    const bool quiet = static_cast<int32_t>(now - quiet_until) < 0;
    feel_edge(edge, kind == settings::Textures && !quiet);
    touch::texture(kind == settings::Textures && !quiet ? touch::Texture{feel.air, feel.air_hz, feel.breadth, feel.grit, feel.ticks, feel.side} : touch::Texture{});
    if (!quiet) heart(kind == settings::Heartbeat ? way : std::nullopt, now);
    hum(feel);
    slow_down(feel.gap < 180 ? std::optional(feel.gap) : std::nullopt, feel.on_point, now);
}

void preview(int setting) {
    touch::on_frame();
    if (setting == settings::HeightHum) {  // sound, no controller needed
        g_show_until = GetTickCount() + 900;
        return;
    }
    if (const std::string why = touch::trouble(); !why.empty()) speech::say(why, false);
    else if (setting == settings::FallThud) { if (settings::get(settings::FallThud)) touch::thud(1.1f, 0.5f); }
    else if (setting == settings::RiseScrape) { if (settings::get(settings::RiseScrape)) touch::scrape(1.1f, 0.5f); }
    else if (setting == settings::StickySights) return;
    else if (setting == settings::GyroAiming) { if (settings::get(settings::GyroAiming) && !touch::turning_known()) speech::say("The movement of the controller cannot be read", false); }
    else if (setting == settings::AimFeel && settings::get(settings::AimFeel) != settings::Heartbeat) { if (settings::get(settings::AimFeel)) touch::click(); }
    else touch::beat(0.9f, 0.5f, 95, false);
}
}  // namespace re2a::aim_touch
