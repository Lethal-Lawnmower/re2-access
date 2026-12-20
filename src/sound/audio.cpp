// SPDX-License-Identifier: GPL-3.0-only
#include "audio.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <list>
#include <mutex>

#include "../log.h"

namespace re2a::audio {
namespace {

constexpr int kBlockFrames = kSampleRate / 100;  // 10 ms
constexpr int kBlocks = 5;                       // at most 50 ms between a cue and its sound

struct Voice { std::vector<float> samples; size_t at = 0; };
std::mutex g_mutex;  // guards everything here
bool (*g_stream)(float* out) = nullptr;
std::list<Voice> g_voices;
bool g_started = false;
HANDLE g_wake = nullptr;

// Adds up the sounds that are playing. False when there are none.
bool mix(int16_t* out) {
    std::lock_guard lock(g_mutex);
    float block[kBlockFrames * 2] = {};
    const bool streaming = g_stream && g_stream(block);
    if (g_voices.empty() && !streaming) return false;
    for (auto voice = g_voices.begin(); voice != g_voices.end();) {
        const size_t count = std::min(std::size(block), voice->samples.size() - voice->at);
        for (size_t i = 0; i < count; ++i) block[i] += voice->samples[voice->at + i];
        voice->at += count;
        voice = voice->at >= voice->samples.size() ? g_voices.erase(voice) : std::next(voice);
    }
    for (size_t i = 0; i < std::size(block); ++i) out[i] = static_cast<int16_t>(std::clamp(block[i], -1.0f, 1.0f) * 32000);
    return true;
}

DWORD WINAPI run(void*) {
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, kSampleRate, kSampleRate * 4, 4, 16, 0};
    static int16_t samples[kBlocks][kBlockFrames * 2];
    // Again from the start when the output is lost, for example a headset that was switched off: otherwise all cues stay silent until the game is restarted.
    for (int tries = 0;; ++tries, Sleep(3000)) {
    HWAVEOUT device = nullptr;
    const MMRESULT opened = waveOutOpen(&device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(g_wake), 0, CALLBACK_EVENT);
    if (opened == MMSYSERR_NOERROR || tries == 0) log_write("cues: sound output %s", opened == MMSYSERR_NOERROR ? "ready" : "failed");
    if (opened != MMSYSERR_NOERROR) continue;
    WAVEHDR headers[kBlocks] = {};
    for (int i = 0; i < kBlocks; ++i) {
        headers[i].lpData = reinterpret_cast<LPSTR>(samples[i]);
        headers[i].dwBufferLength = sizeof samples[i];
        waveOutPrepareHeader(device, &headers[i], sizeof(WAVEHDR));
        headers[i].dwFlags |= WHDR_DONE;
    }
    for (int next = 0;;) {
        // Blocks return in the order they were sent.
        if ((headers[next].dwFlags & WHDR_DONE) && mix(samples[next])) {
            headers[next].dwFlags &= ~WHDR_DONE;
            if (const MMRESULT sent = waveOutWrite(device, &headers[next], sizeof(WAVEHDR)); sent != MMSYSERR_NOERROR) { log_write("cues: sound output lost, error %u", sent); break; }
            next = (next + 1) % kBlocks;
        } else {
            WaitForSingleObject(g_wake, INFINITE);
        }
    }
    waveOutReset(device);
    for (WAVEHDR& header : headers) waveOutUnprepareHeader(device, &header, sizeof header);
    waveOutClose(device);
    }
}

}  // namespace

// Under the lock.
static void start_once() {
    if (g_started) return;
    g_started = true;
    g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    CloseHandle(CreateThread(nullptr, 0, run, nullptr, 0, nullptr));
}

void set_stream(bool (*stream)(float* out)) {
    std::lock_guard lock(g_mutex);
    g_stream = stream;
}

void wake() {
    std::lock_guard lock(g_mutex);
    start_once();
    SetEvent(g_wake);
}

void play(std::vector<float> samples) {
    std::lock_guard lock(g_mutex);
    start_once();
    if (g_voices.size() < 12) g_voices.push_back({std::move(samples)});
    SetEvent(g_wake);
}

void stop() {
    constexpr size_t kFade = kSampleRate / 200;  // 5 ms, so it does not click
    std::lock_guard lock(g_mutex);
    for (Voice& voice : g_voices) {
        if (voice.samples.size() > voice.at + 2 * kFade) voice.samples.erase(voice.samples.begin() + voice.at + 2 * kFade, voice.samples.end());
        for (size_t i = voice.at; i < voice.samples.size(); ++i) voice.samples[i] *= 1.0f - static_cast<float>((i - voice.at) / 2) / kFade;
    }
}

}  // namespace re2a::audio
