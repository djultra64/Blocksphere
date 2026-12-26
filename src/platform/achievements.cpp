#include "tetrisphere/achievements.h"
#include "achievement_services.h"
#include <rc_client.h>
#include <rc_consoles.h>
#include <rc_hash.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <future>
#include <mutex>

namespace tetrisphere::achievements {
namespace {
using Clock = std::chrono::steady_clock;
using Completion = std::function<void()>;
using Work = std::function<Completion()>;
std::mutex mutex;
Panel panel;
std::string password, previous, hash, agent;
std::deque<Work> work;
std::future<Completion> pending;
std::deque<std::string> notices;
Clock::time_point expiry{};
rc_client_t* client = nullptr;
const std::uint8_t* memory = nullptr;
bool stopping = false;
std::uint64_t last_retrace = UINT64_MAX;

void clear(std::string& value) {
    volatile char* p = value.data();
    for (size_t i = 0; i < value.size(); ++i) p[i] = 0;
    value.clear();
}

// SDK calls and completions run only under mutex. The I/O worker has no
// access to the client, guest memory, or the menu.
void pump() {
    using namespace std::chrono_literals;
    if (pending.valid()) {
        if (pending.wait_for(0ms) != std::future_status::ready) return;
        pending.get()();
    }
    if (!work.empty()) {
        pending = std::async(std::launch::async, std::move(work.front()));
        work.pop_front();
    }
}

uint32_t read_memory(uint32_t address, uint8_t* out, uint32_t count, rc_client_t*) {
    // N64 RA offsets use the native little-endian word layout (as in Mupen).
    // The extra MiB allocated for host graphics is not console RAM.
    constexpr uint32_t size = 8 * 1024 * 1024;
    if (!memory || address >= size || count > size - address) return 0;
    std::memcpy(out, memory + address, count);
    return count;
}

void send(const rc_api_request_t* request, rc_client_server_callback_t complete,
          void* context, rc_client_t*) {
    const bool allowed = request->url && request->post_data &&
        std::strcmp(request->url, "https://retroachievements.org/dorequest.php") == 0;
    work.emplace_back([allowed, complete, context, ua = agent,
                       data = std::string(allowed ? request->post_data : "")]() mutable {
        auto result = allowed ? post(ua, data) : Response{-1, {}};
        clear(data);
        return [complete, context, result = std::move(result)]() mutable {
            const rc_api_server_response_t response{
                result.code > 0 ? result.body.c_str() : nullptr, result.body.size(), result.code};
            complete(&response, context);
            clear(result.body);
        };
    });
}

void refresh() {
    auto* list = rc_client_create_achievement_list(client, RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE,
                                                   RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_LOCK_STATE);
    if (!list) return;
    panel.entries.clear();
    for (unsigned i = 0; i < list->num_buckets; ++i) {
        const auto& bucket = list->buckets[i];
        for (unsigned j = 0; j < bucket.num_achievements; ++j) {
            const auto& a = *bucket.achievements[j];
            panel.entries.push_back({a.id, a.points, a.title ? a.title : "",
                                     a.description ? a.description : "", a.unlocked != 0});
        }
    }
    rc_client_destroy_achievement_list(list);
    std::sort(panel.entries.begin(), panel.entries.end(),
              [](const Entry& a, const Entry& b) { return a.id < b.id; });
}

void event(const rc_client_event_t* e, rc_client_t*) {
    switch (e->type) {
    case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:
        if (e->achievement) {
            for (auto& item : panel.entries) {
                if (item.id != e->achievement->id) continue;
                item.unlocked = true;
                notices.push_back(item.title);
                break;
            }
        }
        break;
    case RC_CLIENT_EVENT_SERVER_ERROR: panel.status = "SYNC FAILED"; break;
    case RC_CLIENT_EVENT_DISCONNECTED: panel.status = "SYNC PENDING"; break;
    case RC_CLIENT_EVENT_RECONNECTED: panel.status.clear(); break;
    }
}

void loaded(int result, const char*, rc_client_t*, void*) {
    panel.busy = false;
    panel.focus = 0;
    if (result != RC_OK) {
        panel.status = "SET UNAVAILABLE";
        return;
    }
    refresh();
    if (panel.entries.empty()) panel.status = "SET UNAVAILABLE";
}

void remove_token() {
    work.emplace_back([] {
        const bool ok = forget();
        return [ok] { if (!ok) panel.status = "COULD NOT FORGET"; };
    });
}

void logged_in(int result, const char*, rc_client_t*, void*) {
    if (result != RC_OK) {
        panel.busy = false;
        const bool rejected = result == RC_INVALID_CREDENTIALS || result == RC_EXPIRED_TOKEN;
        panel.status = rejected ? "CHECK LOGIN" : "CONNECTION FAILED";
        if (rejected && panel.remember) {
            panel.remember = false;
            remove_token();
        }
        return;
    }
    const auto* user = rc_client_get_user_info(client);
    panel.connected = true;
    panel.username = user->username;
    panel.status.clear();
    panel.focus = 0;
    if (panel.remember) {
        work.emplace_back([credential = Credential{user->username, user->token}]() mutable {
            const bool ok = remember(credential);
            clear(credential.token);
            return [ok] { if (!ok) panel.status = "SESSION ONLY"; };
        });
    }
    rc_client_begin_load_game(client, hash.c_str(), loaded, nullptr);
}

void sign_in(bool token, std::string& secret) {
    panel.busy = true;
    panel.status = "CONNECTING";
    panel.password_length = 0;
    if (token)
        rc_client_begin_login_with_token(client, panel.username.c_str(), secret.c_str(), logged_in, nullptr);
    else
        rc_client_begin_login_with_password(client, panel.username.c_str(), secret.c_str(), logged_in, nullptr);
    clear(secret);
}

void leave() {
    panel.active = panel.editing = false;
    panel.password_length = 0;
    clear(password);
    clear(previous);
}
}

void initialize(std::span<const uint8_t> rom, uint8_t* ram) {
    std::lock_guard lock(mutex);
    if (std::getenv("TETRISPHERE_QA_CONTROLLERS") || std::getenv("TETRISPHERE_TRACE_PATH")) {
        panel.status = "OFFLINE";
        return;
    }
    rc_hash_iterator_t iterator{};
    char digest[33]{};
    rc_hash_initialize_iterator(&iterator, "game.z64", rom.data(), rom.size());
    const bool valid = rc_hash_generate(digest, RC_CONSOLE_NINTENDO_64, &iterator) != 0;
    rc_hash_destroy_iterator(&iterator);
    if (!valid) { panel.status = "SET UNAVAILABLE"; return; }
    memory = ram;
    hash = digest;
    client = rc_client_create(read_memory, send);
    if (!client) { panel.status = "OFFLINE"; return; }
    rc_client_set_hardcore_enabled(client, 0);
    rc_client_set_allow_background_memory_reads(client, 0);
    rc_client_set_event_handler(client, event);
    char clause[128]{};
    rc_client_get_user_agent_clause(client, clause, sizeof(clause));
    agent = std::string("Blocksphere/" BLOCKSPHERE_VERSION " (" BLOCKSPHERE_OS ") ") + clause;
    panel.busy = true;
    work.emplace_back([] {
        return [credential = restore()]() mutable {
            panel.busy = false;
            if (stopping || credential.user.empty() || credential.token.empty()) return;
            panel.username = credential.user;
            panel.remember = true;
            sign_in(true, credential.token);
        };
    });
}

void frame(std::uint64_t retrace) {
    std::lock_guard lock(mutex);
    if (!client || stopping || last_retrace == retrace) return;
    last_retrace = retrace;
    pump();
    rc_client_do_frame(client);
}

void shutdown() {
    std::lock_guard lock(mutex);
    stopping = true;
    leave();
    if (!client) return;
    // Finish queued submissions before tearing down the SDK.
    while (pending.valid() || !work.empty()) {
        if (pending.valid()) pending.wait();
        pump();
    }
    rc_client_destroy(client);
    client = nullptr;
    memory = nullptr;
}

bool editing() { std::lock_guard lock(mutex); return panel.editing; }
Panel snapshot() { std::lock_guard lock(mutex); return panel; }
void open() { std::lock_guard lock(mutex); panel.active = true; panel.focus = 0; }
void close() { std::lock_guard lock(mutex); leave(); }

bool command(ControlsCommand action) {
    std::lock_guard lock(mutex);
    if (!panel.active) return false;
    if (panel.editing) {
        if (action == ControlsCommand::Back || action == ControlsCommand::Disconnect ||
            action == ControlsCommand::Activate) {
            if (action != ControlsCommand::Activate) {
                if (panel.focus == 0) panel.username = previous;
                else password.swap(previous);
            }
            clear(previous);
            panel.editing = false;
            panel.password_length = unsigned(password.size());
        }
        return true;
    }
    if (action == ControlsCommand::Back) { leave(); return true; }
    if (!client || panel.busy) return true;
    const int count = panel.connected ? int(panel.entries.size()) + 1 : 4;
    if (action == ControlsCommand::Next || action == ControlsCommand::Previous) {
        panel.focus = (panel.focus + (action == ControlsCommand::Next ? 1 : count - 1)) % count;
    } else if (panel.connected) {
        if (action == ControlsCommand::Activate && panel.focus == count - 1) {
            rc_client_logout(client);
            notices.clear();
            expiry = {};
            panel = {};
            panel.active = true;
            remove_token();
        } else if (action == ControlsCommand::Left || action == ControlsCommand::Right) {
            // Paging must never focus Sign Out.
            if (panel.focus < count - 1)
                panel.focus = std::clamp(panel.focus + (action == ControlsCommand::Left ? -4 : 4), 0, count - 2);
        }
    } else if (action == ControlsCommand::Activate) {
        if (panel.focus < 2) {
            panel.editing = true;
            panel.status.clear();
            previous = panel.focus ? password : panel.username;
            if (panel.focus) { clear(password); panel.password_length = 0; }
        } else if (panel.focus == 2) {
            panel.remember = !panel.remember;
            if (!panel.remember) remove_token();
        }
        else if (password.empty() || panel.username.empty()) panel.status = "CHECK LOGIN";
        else sign_in(false, password);
    }
    return true;
}

void type(std::string_view input) {
    std::lock_guard lock(mutex);
    if (!panel.editing) return;
    auto& field = panel.focus ? password : panel.username;
    if (field.size() + input.size() <= (panel.focus ? 256u : 64u)) field.append(input);
    panel.password_length = unsigned(password.size());
}
void erase() {
    std::lock_guard lock(mutex);
    if (!panel.editing) return;
    auto& field = panel.focus ? password : panel.username;
    while (!field.empty()) {
        const unsigned char c = field.back();
        field.back() = 0;
        field.pop_back();
        if ((c & 0xc0) != 0x80) break;
    }
    panel.password_length = unsigned(password.size());
}
std::string notification() {
    std::lock_guard lock(mutex);
    if (notices.empty()) return {};
    const auto now = Clock::now();
    if (expiry == Clock::time_point{}) expiry = now + std::chrono::seconds(5);
    if (now >= expiry) {
        notices.pop_front();
        expiry = {};
        return {};
    }
    return notices.front();
}
}
