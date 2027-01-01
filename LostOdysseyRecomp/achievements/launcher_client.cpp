#include "launcher_client.h"

// The launcher only starts desktop builds.
#if defined(__ANDROID__) || defined(__SWITCH__) || defined(__NX__)
namespace achievements::launcher {
void Start(Session) {}
void Award(uint16_t) {}
void SaveLoaded() {}
void Cheated() {}
bool ShowsToasts() { return false; }
}
#else
#include "../discord/ipc_transport.h"
#include "../os/json.h"

#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

namespace achievements::launcher {
namespace {
using Json = nlohmann::json;
using namespace std::chrono_literals;

constexpr size_t MaxPending = 4096;
constexpr size_t MaxInput = 256 * 1024; // the longest line the launcher sends

std::string Line(const Json& message) {
    return message.dump(-1, ' ', false, Json::error_handler_t::replace) + '\n';
}

class Client {
public:
    explicit Client(Session session) : session_(std::move(session)) {
#ifdef _WIN32
        constexpr std::string_view prefix = "\\\\.\\pipe\\";
        if (!session_.endpoint.starts_with(prefix)) session_.endpoint.insert(0, prefix);
#endif
        for (const auto id : session_.earned) Queue({{"t", "native"}, {"id", id}, {"earlier", true}});
        std::thread([this] { Run(); }).detach();
    }

    void Award(uint16_t id) {
        {
            std::lock_guard lock(mutex_);
            if (!awarded_.insert(id).second) return;
        }
        Queue({{"t", "native"}, {"id", id}, {"frame", session_.frame()}});
    }
    void SaveLoaded() {
        {
            std::lock_guard lock(mutex_);
            awarded_.clear();
        }
        Queue({{"t", "save_loaded"}, {"frame", session_.frame()}});
    }
    void Cheated() {
        if (!cheated_.exchange(true)) Queue({{"t", "casual"}, {"reason", "cheats"}});
    }
    bool Quiet() const { return quiet_.load(std::memory_order_relaxed); }

private:
    void Queue(const Json& message) {
        std::lock_guard lock(mutex_);
        if (pending_.size() < MaxPending) pending_.push_back(Line(message));
    }

    bool Send(const std::string& line) {
        return transport_.Write({reinterpret_cast<const uint8_t*>(line.data()), line.size()}, 5s);
    }

    bool Connect() {
        if (!transport_.Connect({session_.endpoint})) return false;
        Json list = Json::array();
        for (const auto& title : session_.titles)
            list.push_back({{"id", title.id}, {"title", title.name}, {"description", title.description}, {"gamerscore", title.score}});
        return Send(Line({{"t", "hello"}, {"sdk", 1}, {"console", "x360"}, {"memory", false},
                   {"game", "lostodysseyrecomp"}, {"version", session_.version}})) &&
            Send(Line({{"t", "native_list"}, {"achievements", std::move(list)}}));
    }

    // A line leaves the queue once it went out whole; one cut off goes again on the next connection.
    bool SendPending() {
        for (;;) {
            std::string line;
            {
                std::lock_guard lock(mutex_);
                if (pending_.empty()) return true;
                line = pending_.front();
            }
            if (!Send(line)) return false;
            std::lock_guard lock(mutex_);
            pending_.pop_front();
        }
    }

    bool Receive() {
        std::array<uint8_t, 4096> bytes;
        const int count = transport_.Read(bytes, 100ms);
        if (count < 0) return false;
        input_.append(reinterpret_cast<const char*>(bytes.data()), size_t(count));
        for (size_t end; (end = input_.find('\n')) != std::string::npos; input_.erase(0, end + 1)) {
            const auto message = Json::parse(input_.begin(), input_.begin() + ptrdiff_t(end), nullptr, false);
            const auto type = message.is_object() ? message.value("t", Json()) : Json();
            if (type == "quiet") quiet_ = true;
            // The list's rules are for games read from memory; this one has none to check.
            else if (type == "list" && !Send(Line({{"t", "list_ok"}, {"rules", 0}, {"boards", 0}, {"presence", false}}))) return false;
        }
        if (input_.size() > MaxInput) input_.clear();
        return true;
    }

    void Run() {
        bool reported = false;
        for (;;) {
            if (Connect()) {
                session_.log("achievements: connected to RecompLauncher");
                reported = false;
                while (SendPending() && Receive()) {}
                session_.log("achievements: RecompLauncher closed the connection");
            } else if (!std::exchange(reported, true)) {
                session_.log("achievements: RecompLauncher does not answer (error " + std::to_string(transport_.LastError()) + "), trying again");
            }
            transport_.Close();
            quiet_ = false;
            input_.clear();
            std::this_thread::sleep_for(2s);
        }
    }

    Session session_;
    discord_rpc::IpcTransport transport_;
    std::string input_;
    std::mutex mutex_;
    std::deque<std::string> pending_;
    std::set<uint16_t> awarded_; // since the last loaded save
    std::atomic<bool> quiet_{false}, cheated_{false};
};

// Never destroyed: the worker runs until the process ends.
std::atomic<Client*> client{nullptr};
}

void Start(Session session) {
    if (!session.endpoint.empty() && !client.load()) client = new Client(std::move(session));
}
void Award(uint16_t id) { if (auto* c = client.load()) c->Award(id); }
void SaveLoaded() { if (auto* c = client.load()) c->SaveLoaded(); }
void Cheated() { if (auto* c = client.load()) c->Cheated(); }
bool ShowsToasts() { const auto* c = client.load(); return c && c->Quiet(); }
}
#endif
