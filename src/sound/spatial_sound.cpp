// SPDX-License-Identifier: GPL-3.0-only
#include "spatial_sound.h"

#include <windows.h>

#include <phonon.h>

#include <algorithm>
#include <cmath>
#include <mutex>

#include "../log.h"
#include "audio.h"
#include "height_hum.h"

namespace re2a::spatial {
namespace {

// The functions in use, found by name, so that the mod also starts without the library.
#define RE2A_PHONON(X)                                                                                                                                  \
    X(iplContextCreate) X(iplHRTFCreate) X(iplAudioBufferAllocate) X(iplBinauralEffectCreate) X(iplBinauralEffectReset) X(iplBinauralEffectApply)       \
    X(iplDirectEffectCreate) X(iplDirectEffectReset) X(iplDirectEffectApply) X(iplSceneCreate) X(iplSceneRelease) X(iplSceneCommit)                     \
    X(iplStaticMeshCreate) X(iplStaticMeshRelease) X(iplStaticMeshAdd) X(iplSimulatorCreate) X(iplSimulatorRelease) X(iplSimulatorSetScene)             \
    X(iplSimulatorCommit) X(iplSimulatorSetSharedInputs) X(iplSimulatorRunDirect) X(iplSourceCreate) X(iplSourceRelease) X(iplSourceAdd)                \
    X(iplSourceSetInputs) X(iplSourceGetOutputs)
struct Library {
#define RE2A_FIELD(name) decltype(&::name) name = nullptr;
    RE2A_PHONON(RE2A_FIELD)
#undef RE2A_FIELD
} g_ipl;

constexpr int kVoices = 12, kTailBlocks = 3, kLookEvery = 8;  // a look at the walls every 80 ms

struct Voice {
    IPLBinauralEffect binaural = nullptr;
    IPLDirectEffect direct = nullptr;
    Sound sound;
    size_t next = 0;
    int tail = 0, look = 0;   // blocks left after the last sample; blocks until the next look
    bool busy = false;
    IPLDirectEffectParams heard = {};
};

struct Walls { IPLScene scene = nullptr; IPLStaticMesh mesh = nullptr; IPLSimulator simulator = nullptr; IPLSource source = nullptr; };

std::mutex g_mutex;  // guards everything below
bool g_ready = false;
IPLContext g_context = nullptr;
IPLHRTF g_hrtf = nullptr;
Voice g_voices[kVoices];
Walls g_walls;
IPLAudioBuffer g_mono = {}, g_dull = {}, g_stereo = {};
Spot g_ears;
HeightHum g_hum;
IPLBinauralEffect g_hum_effect = nullptr;
float g_hum_right = 0, g_hum_up = 0;
bool g_hum_3d = true;
int g_hum_left = 0;        // blocks until it ends by itself, so that a game that stands still does not go on humming
float g_yaw = 0;

// Both worlds are right-handed with y up, in metres.
IPLVector3 turned(const Spot& p) { return {p.x, p.y, p.z}; }

void IPLCALL note(IPLLogLevel level, const char* message) { if (level == IPL_LOGLEVEL_ERROR) log_write("3D sound: %s", message); }

void release(Walls& w) {
    if (w.source) g_ipl.iplSourceRelease(&w.source);
    if (w.simulator) g_ipl.iplSimulatorRelease(&w.simulator);
    if (w.mesh) g_ipl.iplStaticMeshRelease(&w.mesh);
    if (w.scene) g_ipl.iplSceneRelease(&w.scene);
    w = {};
}

IPLCoordinateSpace3 space(const Spot& at) { return {{1, 0, 0}, {0, 1, 0}, {0, 0, -1}, turned(at)}; }

// One ray from the ears to the sound, and what the walls between let through.
void look(Voice& v) {
    v.heard.occlusion = 1;
    for (float& t : v.heard.transmission) t = 1;
    if (!v.sound.muffled || !g_walls.source) return;
    IPLSimulationInputs in = {};
    in.flags = IPL_SIMULATIONFLAGS_DIRECT;
    in.directFlags = static_cast<IPLDirectSimulationFlags>(IPL_DIRECTSIMULATIONFLAGS_OCCLUSION | IPL_DIRECTSIMULATIONFLAGS_TRANSMISSION);
    in.source = space(v.sound.at);
    in.occlusionType = IPL_OCCLUSIONTYPE_RAYCAST;
    in.numTransmissionRays = 4;
    g_ipl.iplSourceSetInputs(g_walls.source, IPL_SIMULATIONFLAGS_DIRECT, &in);
    g_ipl.iplSimulatorRunDirect(g_walls.simulator);
    IPLSimulationOutputs out = {};
    g_ipl.iplSourceGetOutputs(g_walls.source, IPL_SIMULATIONFLAGS_DIRECT, &out);
    v.heard.occlusion = out.direct.occlusion;
    for (int i = 0; i < IPL_NUM_BANDS; ++i) v.heard.transmission[i] = out.direct.transmission[i];
}

void render(Voice& v, float* out) {
    for (int i = 0; i < kFrames; ++i) g_mono.data[0][i] = v.next < v.sound.samples.size() ? v.sound.samples[v.next++] * v.sound.volume : 0;
    if (v.next >= v.sound.samples.size() && --v.tail <= 0) v.busy = false;
    const float x = v.sound.at.x - g_ears.x, y = v.sound.at.y - g_ears.y, z = v.sound.at.z - g_ears.z, distance = std::sqrt(x * x + y * y + z * z);
    if (v.look-- <= 0) v.look = kLookEvery, look(v);
    v.heard.flags = static_cast<IPLDirectEffectFlags>(IPL_DIRECTEFFECTFLAGS_APPLYDISTANCEATTENUATION | IPL_DIRECTEFFECTFLAGS_APPLYAIRABSORPTION | IPL_DIRECTEFFECTFLAGS_APPLYOCCLUSION |
                                                      IPL_DIRECTEFFECTFLAGS_APPLYTRANSMISSION);
    v.heard.transmissionType = IPL_TRANSMISSIONTYPE_FREQDEPENDENT;
    v.heard.distanceAttenuation = std::min(1.0f, v.sound.near_to / std::max(distance, 0.01f));
    static constexpr float kAir[IPL_NUM_BANDS] = {0.0002f, 0.0017f, 0.0182f};  // per metre, Steam Audio's own standard
    for (int i = 0; i < IPL_NUM_BANDS; ++i) v.heard.airAbsorption[i] = std::exp(-kAir[i] * distance);
    g_ipl.iplDirectEffectApply(v.direct, &v.heard, &g_mono, &g_dull);
    IPLBinauralEffectParams where = {};
    const float ahead = x * std::sin(g_yaw) + z * std::cos(g_yaw), right = -x * std::cos(g_yaw) + z * std::sin(g_yaw);
    where.direction = distance < 0.2f ? IPLVector3{0, 0, -1} : IPLVector3{right / distance, y / distance, -ahead / distance};
    where.interpolation = IPL_HRTFINTERPOLATION_BILINEAR;
    where.spatialBlend = 1;
    where.hrtf = g_hrtf;
    g_ipl.iplBinauralEffectApply(v.binaural, &where, &g_dull, &g_stereo);
    for (int i = 0; i < kFrames; ++i) out[2 * i] += g_stereo.data[0][i], out[2 * i + 1] += g_stereo.data[1][i];
}

bool render_hum(float* out) {
    if (g_hum_left > 0 && --g_hum_left == 0) g_hum.set(220, 0, 0.5f);
    if (g_hum.silent()) return false;
    if (!g_hum_3d) { g_hum.plain(out, kFrames); return true; }
    g_hum.rich(g_mono.data[0], kFrames);
    const float right = g_hum_right / 57.29578f, up = g_hum_up / 57.29578f;
    IPLBinauralEffectParams where = {};
    where.direction = {std::sin(right) * std::cos(up), std::sin(up), -std::cos(right) * std::cos(up)};
    where.interpolation = IPL_HRTFINTERPOLATION_BILINEAR;
    where.spatialBlend = 1;
    where.hrtf = g_hrtf;
    g_ipl.iplBinauralEffectApply(g_hum_effect, &where, &g_mono, &g_stereo);
    for (int i = 0; i < kFrames; ++i) out[2 * i] += g_stereo.data[0][i], out[2 * i + 1] += g_stereo.data[1][i];
    return true;
}

bool load(const std::wstring& folder) {
    const HMODULE dll = LoadLibraryW((folder + L"\\phonon.dll").c_str());
    if (!dll) { log_write("3D sound: phonon.dll could not be loaded, error %lu", GetLastError()); return false; }
#define RE2A_FIND(name)                                                                                          \
    g_ipl.name = reinterpret_cast<decltype(g_ipl.name)>(reinterpret_cast<void*>(GetProcAddress(dll, #name))); \
    if (!g_ipl.name) { log_write("3D sound: %s is missing", #name); return false; }
    RE2A_PHONON(RE2A_FIND)
#undef RE2A_FIND
    IPLContextSettings context = {};
    context.version = STEAMAUDIO_VERSION;
    context.logCallback = note;
    context.simdLevel = IPL_SIMDLEVEL_AVX2;  // at most; the library looks at the processor
    IPLAudioSettings audio = {kSampleRate, kFrames};
    IPLHRTFSettings hrtf = {};
    hrtf.type = IPL_HRTFTYPE_DEFAULT;
    hrtf.volume = 1;
    if (g_ipl.iplContextCreate(&context, &g_context) != IPL_STATUS_SUCCESS || g_ipl.iplHRTFCreate(g_context, &audio, &hrtf, &g_hrtf) != IPL_STATUS_SUCCESS) return false;
    IPLBinauralEffectSettings binaural = {g_hrtf};
    IPLDirectEffectSettings direct = {1};
    for (Voice& v : g_voices)
        if (g_ipl.iplBinauralEffectCreate(g_context, &audio, &binaural, &v.binaural) != IPL_STATUS_SUCCESS ||
            g_ipl.iplDirectEffectCreate(g_context, &audio, &direct, &v.direct) != IPL_STATUS_SUCCESS) return false;
    if (g_ipl.iplBinauralEffectCreate(g_context, &audio, &binaural, &g_hum_effect) != IPL_STATUS_SUCCESS) return false;
    return g_ipl.iplAudioBufferAllocate(g_context, 1, kFrames, &g_mono) == IPL_STATUS_SUCCESS && g_ipl.iplAudioBufferAllocate(g_context, 1, kFrames, &g_dull) == IPL_STATUS_SUCCESS &&
           g_ipl.iplAudioBufferAllocate(g_context, 2, kFrames, &g_stereo) == IPL_STATUS_SUCCESS;
}

}  // namespace

bool start(const std::wstring& folder) {
    std::lock_guard lock(g_mutex);
    if (!g_ready) {
        g_ready = load(folder);
        log_write("3D sound: Steam Audio %u.%u.%u %s", STEAMAUDIO_VERSION_MAJOR, STEAMAUDIO_VERSION_MINOR, STEAMAUDIO_VERSION_PATCH, g_ready ? "ready" : "failed");
    }
    return g_ready;
}
bool ready() { std::lock_guard lock(g_mutex); return g_ready; }

bool set_walls(const std::vector<float>& triangles) {
    if (!ready()) return false;
    Walls walls;
    if (triangles.size() < 9) {
        std::lock_guard lock(g_mutex);
        release(g_walls);
        return true;
    }
    IPLSceneSettings scene = {};
    scene.type = IPL_SCENETYPE_DEFAULT;
    std::vector<IPLVector3> corners;
    std::vector<IPLTriangle> faces(triangles.size() / 9);
    corners.reserve(faces.size() * 3);
    for (size_t i = 0; i + 2 < faces.size() * 9; i += 3) corners.push_back(turned({triangles[i], triangles[i + 1], triangles[i + 2]}));
    for (size_t i = 0; i < faces.size(); ++i) for (int k = 0; k < 3; ++k) faces[i].indices[k] = static_cast<IPLint32>(3 * i + k);
    std::vector<IPLint32> material(faces.size());
    IPLMaterial stone = {{0.1f, 0.2f, 0.3f}, 0.05f, {0.35f, 0.12f, 0.03f}};  // a wall muffles, but an object behind it can still be heard
    IPLStaticMeshSettings mesh = {static_cast<IPLint32>(corners.size()), static_cast<IPLint32>(faces.size()), 1, corners.data(), faces.data(), material.data(), &stone};
    IPLSimulationSettings settings = {};
    settings.flags = IPL_SIMULATIONFLAGS_DIRECT;
    settings.sceneType = scene.type;
    settings.maxNumOcclusionSamples = 1;
    settings.maxNumSources = 1;
    settings.numThreads = 1;
    settings.samplingRate = kSampleRate;
    settings.frameSize = kFrames;
    IPLSourceSettings source = {IPL_SIMULATIONFLAGS_DIRECT};
    const bool good = g_ipl.iplSceneCreate(g_context, &scene, &walls.scene) == IPL_STATUS_SUCCESS && g_ipl.iplStaticMeshCreate(walls.scene, &mesh, &walls.mesh) == IPL_STATUS_SUCCESS &&
                      g_ipl.iplSimulatorCreate(g_context, &settings, &walls.simulator) == IPL_STATUS_SUCCESS && g_ipl.iplSourceCreate(walls.simulator, &source, &walls.source) == IPL_STATUS_SUCCESS;
    if (good) {
        g_ipl.iplStaticMeshAdd(walls.mesh, walls.scene);
        g_ipl.iplSceneCommit(walls.scene);
        g_ipl.iplSimulatorSetScene(walls.simulator, walls.scene);
        g_ipl.iplSourceAdd(walls.source, walls.simulator);
        g_ipl.iplSimulatorCommit(walls.simulator);
    }
    {
        std::lock_guard lock(g_mutex);
        if (good) std::swap(walls, g_walls);
        for (Voice& v : g_voices) v.look = 0;
    }
    release(walls);
    log_write("3D sound: walls of %u triangles %s", static_cast<unsigned>(faces.size()), good ? "ready" : "failed");
    return good;
}

void set_listener(Spot at, float yaw) {
    std::lock_guard lock(g_mutex);
    g_ears = at;
    g_yaw = yaw;
}

void set_hum(float hz, float strength, float right, float up, float side, bool in_3d) {
    std::lock_guard lock(g_mutex);
    if (!g_ready) return;
    if (strength > 0) {
        if (g_hum.silent()) g_ipl.iplBinauralEffectReset(g_hum_effect);
        g_hum_right = right, g_hum_up = up, g_hum_3d = in_3d, g_hum_left = 20;
    }
    g_hum.set(hz, strength, side);
}

bool play(Sound sound) {
    std::lock_guard lock(g_mutex);
    if (!g_ready || sound.samples.empty() || sound.volume <= 0) return false;
    for (Voice& v : g_voices) {
        if (v.busy) continue;
        g_ipl.iplBinauralEffectReset(v.binaural);
        g_ipl.iplDirectEffectReset(v.direct);
        v.sound = std::move(sound);
        v.next = 0;
        v.look = 0;
        v.tail = kTailBlocks;
        v.busy = true;
        return true;
    }
    return false;
}

void stop() {
    constexpr size_t kFade = kSampleRate / 200;  // 5 ms, so it does not click
    std::lock_guard lock(g_mutex);
    for (Voice& v : g_voices) {
        if (!v.busy || v.next >= v.sound.samples.size()) continue;
        std::vector<float>& s = v.sound.samples;
        if (s.size() > v.next + kFade) s.resize(v.next + kFade);
        for (size_t i = v.next; i < s.size(); ++i) s[i] *= 1.0f - static_cast<float>(i - v.next) / kFade;
    }
}

bool render(float* out) {
    std::lock_guard lock(g_mutex);
    if (!g_ready) return false;
    if (g_walls.simulator) {
        IPLSimulationSharedInputs shared = {};
        shared.listener = space(g_ears);
        g_ipl.iplSimulatorSetSharedInputs(g_walls.simulator, IPL_SIMULATIONFLAGS_DIRECT, &shared);
    }
    bool any = render_hum(out);
    for (Voice& v : g_voices) if (v.busy) any = true, render(v, out);
    return any;
}

}  // namespace re2a::spatial
