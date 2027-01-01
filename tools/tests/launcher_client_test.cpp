// Achievements in RecompLauncher: the lines the client sends, over a real pipe or socket.
#include <achievements/launcher_client.h>
#include <os/json.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

using Json = nlohmann::json;
using namespace std::chrono_literals;
namespace launcher = achievements::launcher;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

// The launcher's end: one client at a time.
class Server {
public:
    explicit Server(std::string name) : name_(std::move(name)) {
#ifdef _WIN32
        Create();
#else
        unlink(name_.c_str());
        listener_ = socket(AF_UNIX, SOCK_STREAM, 0);
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        std::snprintf(address.sun_path, sizeof address.sun_path, "%s", name_.c_str());
        CHECK(bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof address) == 0 && listen(listener_, 1) == 0);
#endif
    }
    void Accept() {
#ifdef _WIN32
        CHECK(ConnectNamedPipe(pipe_, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED);
#else
        pollfd ready{listener_, POLLIN, 0};
        CHECK(poll(&ready, 1, 10000) == 1);
        client_ = accept(listener_, nullptr, nullptr);
        CHECK(client_ >= 0);
#endif
    }
    void Drop() {
        input_.clear();
#ifdef _WIN32
        DisconnectNamedPipe(pipe_);
        CloseHandle(pipe_);
        Create();
#else
        close(client_);
#endif
    }
    Json Next() {
        for (;;) {
            if (const auto end = input_.find('\n'); end != std::string::npos) {
                auto message = Json::parse(input_.substr(0, end));
                input_.erase(0, end + 1);
                return message;
            }
            char bytes[4096];
#ifdef _WIN32
            DWORD count = 0;
            CHECK(ReadFile(pipe_, bytes, sizeof bytes, &count, nullptr) && count);
#else
            pollfd ready{client_, POLLIN, 0};
            CHECK(poll(&ready, 1, 10000) == 1);
            const auto count = read(client_, bytes, sizeof bytes);
            CHECK(count > 0);
#endif
            input_.append(bytes, size_t(count));
        }
    }
    void Send(const std::string& text) {
#ifdef _WIN32
        DWORD count = 0;
        CHECK(WriteFile(pipe_, text.data(), DWORD(text.size()), &count, nullptr) && count == text.size());
#else
        CHECK(write(client_, text.data(), text.size()) == ssize_t(text.size()));
#endif
    }

private:
    std::string name_, input_;
#ifdef _WIN32
    void Create() {
        pipe_ = CreateNamedPipeA(name_.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 65536, 65536, 0, nullptr);
        CHECK(pipe_ != INVALID_HANDLE_VALUE);
    }
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
#else
    int listener_ = -1, client_ = -1;
#endif
};

bool Becomes(bool quiet) {
    for (int i = 0; i < 100 && launcher::ShowsToasts() != quiet; ++i) std::this_thread::sleep_for(50ms);
    return launcher::ShowsToasts() == quiet;
}

int main() {
    // A game started without the launcher: nothing happens.
    launcher::Award(1);
    launcher::SaveLoaded();
    launcher::Cheated();
    CHECK(!launcher::ShowsToasts());

#ifdef _WIN32
    const std::string endpoint = "\\\\.\\pipe\\lo-launcher-test-" + std::to_string(GetCurrentProcessId());
#else
    const std::string endpoint = "/tmp/lo-launcher-test-" + std::to_string(getpid());
#endif
    Server server(endpoint);
    static std::atomic<uint64_t> frame{7};
    launcher::Start({endpoint, "1.2.3", {{1, "Survived", "Complete Disc 1.", 125}, {5, "Skill \"Linker\"", "", 30}}, {1},
        [] { return frame.load(); }, [](const std::string& text) { std::puts(text.c_str()); }});
    server.Accept();
    CHECK(server.Next() == Json({{"t", "hello"}, {"sdk", 1}, {"console", "x360"}, {"memory", false},
        {"game", "lostodysseyrecomp"}, {"version", "1.2.3"}}));
    const Json list = {{"t", "native_list"}, {"achievements", {
        {{"id", 1}, {"title", "Survived"}, {"description", "Complete Disc 1."}, {"gamerscore", 125}},
        {{"id", 5}, {"title", "Skill \"Linker\""}, {"description", ""}, {"gamerscore", 30}}}}};
    CHECK(server.Next() == list);
    CHECK(server.Next() == Json({{"t", "native"}, {"id", 1}, {"earlier", true}}));

    // The launcher shows the toasts once it says so, however its lines are cut up.
    CHECK(!launcher::ShowsToasts());
    server.Send("{\"t\":\"list\",\"achievements\":[]}\nnot json\n{\"t\":\"qu");
    server.Send("iet\"}\n");
    CHECK(Becomes(true));
    CHECK(server.Next() == Json({{"t", "list_ok"}, {"rules", 0}, {"boards", 0}, {"presence", false}}));

    // An award counts once until a save is loaded; cheats are reported once.
    launcher::Award(5);
    launcher::Award(5);
    launcher::Cheated();
    launcher::Cheated();
    frame = 9;
    launcher::SaveLoaded();
    launcher::Award(5);
    CHECK(server.Next() == Json({{"t", "native"}, {"id", 5}, {"frame", 7}}));
    CHECK(server.Next() == Json({{"t", "casual"}, {"reason", "cheats"}}));
    CHECK(server.Next() == Json({{"t", "save_loaded"}, {"frame", 9}}));
    CHECK(server.Next() == Json({{"t", "native"}, {"id", 5}, {"frame", 9}}));

    // A lost connection: the game shows its own toasts, and what happened meanwhile arrives later.
    server.Drop();
    CHECK(Becomes(false));
    launcher::Award(1);
    server.Accept();
    CHECK(server.Next()["t"] == "hello");
    CHECK(server.Next() == list);
    CHECK(server.Next() == Json({{"t", "native"}, {"id", 1}, {"frame", 9}}));
#ifndef _WIN32
    unlink(endpoint.c_str());
#endif
    std::puts("PASS");
    std::fflush(stdout);
    std::_Exit(0); // the client's thread runs until the process ends
}
