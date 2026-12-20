// SPDX-License-Identifier: GPL-3.0-only
#include "speech.h"

#include <windows.h>
#include <objbase.h>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <thread>

// The header is only used for types and function signatures. PRISM_STATIC
// stops it declaring dllimport symbols; every function is resolved through
// GetProcAddress below.
#define PRISM_STATIC
#include <prism.h>

#include "log.h"
#include "test_mode.h"
#include "play_file.h"

namespace re2a::speech {
namespace {

struct PrismApi {
    HMODULE module = nullptr;
    decltype(&prism_version_string) version_string = nullptr;
    decltype(&prism_config_init) config_init = nullptr;
    decltype(&prism_init) init = nullptr;
    decltype(&prism_registry_acquire_best) acquire_best = nullptr;
    decltype(&prism_registry_acquire) acquire = nullptr;
    decltype(&prism_backend_get_features) get_features = nullptr;
    decltype(&prism_backend_free) backend_free = nullptr;
    decltype(&prism_backend_name) backend_name = nullptr;
    decltype(&prism_backend_initialize) backend_initialize = nullptr;
    decltype(&prism_backend_output) backend_output = nullptr;
    decltype(&prism_backend_stop) backend_stop = nullptr;
};

enum class RequestKind { Say, Stop };

struct Request {
    RequestKind kind;
    std::string text;
    bool interrupt;
};

std::mutex g_mutex;
std::condition_variable g_wake;
std::deque<Request> g_queue;
bool g_started = false;

std::set<std::string> g_hidden;

std::string for_log(std::string text) {
    std::lock_guard lock(g_mutex);
    for (const std::string& name : g_hidden)
        for (size_t at = 0; (at = text.find(name, at)) != std::string::npos; at += 6) text.replace(at, name.size(), "(name)");
    return text;
}

template <typename T>
bool resolve(HMODULE module, const char* name, T& out) {
    out = reinterpret_cast<T>(reinterpret_cast<void*>(GetProcAddress(module, name)));
    if (!out) log_write("speech: prism.dll is missing export %s", name);
    return out != nullptr;
}

bool load_prism(const std::wstring& mod_directory, PrismApi& api) {
    const std::wstring path = mod_directory + L"\\prism.dll";
    // LOAD_WITH_ALTERED_SEARCH_PATH makes prism.dll's own dependencies resolve
    // from the mod folder first instead of the game's folder.
    api.module = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!api.module) {
        log_write("speech: could not load prism.dll (Windows error %lu)", GetLastError());
        return false;
    }
    return resolve(api.module, "prism_version_string", api.version_string) &&
           resolve(api.module, "prism_config_init", api.config_init) &&
           resolve(api.module, "prism_init", api.init) &&
           resolve(api.module, "prism_registry_acquire_best", api.acquire_best) &&
           resolve(api.module, "prism_registry_acquire", api.acquire) &&
           resolve(api.module, "prism_backend_get_features", api.get_features) &&
           resolve(api.module, "prism_backend_free", api.backend_free) &&
           resolve(api.module, "prism_backend_name", api.backend_name) &&
           resolve(api.module, "prism_backend_initialize", api.backend_initialize) &&
           resolve(api.module, "prism_backend_output", api.backend_output) &&
           resolve(api.module, "prism_backend_stop", api.backend_stop);
}

bool running_under_wine() {
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    return ntdll && GetProcAddress(ntdll, "wine_get_version");
}

// Under Wine, Prism 0.18.3's acquire_best can pick UIA or Wine's SAPI, which
// no Linux screen reader hears. Only the bridged backends reach the desktop,
// so try those in Prism's priority order and report none rather than a mute one.
PrismBackend* acquire_wine_backend(const PrismApi& api, PrismContext* context) {
    for (const PrismBackendId id :
         {PRISM_BACKEND_ORCA, PRISM_BACKEND_SPEECH_DISPATCHER, PRISM_BACKEND_SPIEL}) {
        PrismBackend* backend = api.acquire(context, id);
        if (!backend) continue;
        if (api.get_features(backend) & PRISM_BACKEND_IS_SUPPORTED_AT_RUNTIME) {
            const PrismError error = api.backend_initialize(backend);
            if (error == PRISM_OK || error == PRISM_ERROR_ALREADY_INITIALIZED) return backend;
            log_write("speech: %s bridge failed to open (Prism error %d)",
                       api.backend_name(backend), error);
        }
        api.backend_free(backend);
    }
    return nullptr;
}

// Automated tests set RE2A_SILENT so they never talk over the user's session.
bool silent_mode() { return GetEnvironmentVariableW(L"RE2A_SILENT", nullptr, 0) != 0; }

PrismBackend* open_backend(const PrismApi& api) {
    log_write("speech: Prism %s loaded", api.version_string());

    PrismConfig config = api.config_init();
    if (config.version != PRISM_CONFIG_VERSION) {
        log_write("speech: Prism config version %u, this build expects %u; not starting",
                   config.version, PRISM_CONFIG_VERSION);
        return nullptr;
    }
    PrismContext* context = api.init(&config);
    if (!context) {
        log_write("speech: prism_init failed");
        return nullptr;
    }
    PrismBackend* backend = running_under_wine() ? acquire_wine_backend(api, context)
                                                 : api.acquire_best(context);
    if (!backend) {
        log_write("speech: Prism found no usable speech backend");
        return nullptr;
    }
    const PrismError error = api.backend_initialize(backend);
    // ALREADY_INITIALIZED means a shared backend is ready; that is success.
    if (error != PRISM_OK && error != PRISM_ERROR_ALREADY_INITIALIZED) {
        log_write("speech: backend %s failed to initialise (Prism error %d)",
                   api.backend_name(backend), error);
        return nullptr;
    }
    log_write("speech: using backend %s", api.backend_name(backend));
    return backend;
}

void speech_thread(std::wstring mod_directory) {
    // Several Prism backends use COM (UIA, OneCore, SAPI-based readers).
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    PrismApi api;
    PrismBackend* backend = load_prism(mod_directory, api) ? open_backend(api) : nullptr;
    if (!backend) {
        log_write("speech: unavailable; requests will be logged only");
    } else {
        std::string greeting = std::string("Resident Evil 2 Access test 32 loaded. ") + (test_mode::on() ? "Test mode on, health and ammo refill. " : "") + "Speech through ";
        greeting += api.backend_name(backend);
        // First in line, and not interrupting: the mod may already have queued a
        // warning that must still be heard.
        std::lock_guard lock(g_mutex);
        g_queue.push_front({RequestKind::Say, greeting, false});
    }

    const bool silent = silent_mode();
    if (silent) log_write("speech: RE2A_SILENT is set; nothing will be spoken");

    int failed = 0;
    ULONGLONG again = 0;
    for (;;) {
        Request request;
        {
            std::unique_lock lock(g_mutex);
            g_wake.wait(lock, [] { return !g_queue.empty(); });
            request = std::move(g_queue.front());
            g_queue.pop_front();
        }

        if (request.kind == RequestKind::Stop) {
            if (backend && !silent && api.backend_stop(backend) != PRISM_OK) {
                log_write("speech: stop failed");
            }
            log_write("speech: stop");
            continue;
        }

        log_write("speech: %s\"%s\"", request.interrupt ? "[interrupt] " : "", for_log(request.text).c_str());
        play_file::line("SAY", "%d %s", request.interrupt, for_log(request.text).c_str());
        if (silent || !api.backend_output) continue;
        PrismError error = PRISM_OK;
        if (backend && (error = api.backend_output(backend, request.text.c_str(), request.interrupt)) == PRISM_OK) { failed = 0; continue; }
        if (backend) log_write("speech: output failed (Prism error %d)", error);
        // The screen reader may have been started again: look for it anew, at most every five seconds.
        if ((backend && ++failed < 2) || GetTickCount64() < again) continue;
        again = GetTickCount64() + 5000;
        if (backend) api.backend_free(backend);
        backend = open_backend(api);
        failed = 0;
        if (backend && api.backend_output(backend, request.text.c_str(), request.interrupt) != PRISM_OK) log_write("speech: output failed again");
    }
}

void enqueue(Request request) {
    {
        std::lock_guard lock(g_mutex);
        if (request.interrupt || request.kind == RequestKind::Stop) g_queue.clear();
        else for (const Request& waiting : g_queue) if (waiting.kind == RequestKind::Say && waiting.text == request.text) return;  // already in line
        g_queue.push_back(std::move(request));
    }
    g_wake.notify_one();
}

}  // namespace

void start(const std::wstring& mod_directory) {
    {
        std::lock_guard lock(g_mutex);
        if (g_started) return;
        g_started = true;
    }
    std::thread(speech_thread, mod_directory).detach();
}

void hide_in_log(const std::string& name) {
    if (name.empty()) return;
    std::lock_guard lock(g_mutex);
    g_hidden.insert(name);
}

void say(const std::string& text, bool interrupt) {
    if (text.empty()) return;
    enqueue({RequestKind::Say, text, interrupt});
}

void stop() { enqueue({RequestKind::Stop, {}, false}); }

}  // namespace re2a::speech
