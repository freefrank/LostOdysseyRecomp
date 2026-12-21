#include "prepare_content.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <csignal>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <string_view>

namespace install::prepare_content
{
namespace
{
volatile std::sig_atomic_t interrupted = 0;
void Interrupt(int) { interrupted = 1; }
struct Signals
{
    using Handler = void (*)(int);
    Handler interrupt, terminate;
    Signals()
    {
        interrupted = 0;
        interrupt = std::signal(SIGINT, Interrupt);
        terminate = std::signal(SIGTERM, Interrupt);
    }
    ~Signals()
    {
        if (interrupt != SIG_ERR) std::signal(SIGINT, interrupt);
        if (terminate != SIG_ERR) std::signal(SIGTERM, terminate);
    }
};

// Bump when what the build makes in the game folder changes, so every install builds again.
constexpr int BuildVersion = 1;
constexpr std::string_view RecordHeader = "Lost Odyssey build ";
constexpr const char* NothingKept =
    "The game files from your last setup are missing. Pick your Lost Odyssey discs again to set the game up.";

std::string Utf8(const std::filesystem::path& path)
{
    const auto text = path.generic_u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

// The build version, and the copy it was built from: one "size time path" line per selected
// file. No copy means it isn't known (a folder source, or a build from what was kept).
struct BuildRecord
{
    int version = 0;
    std::optional<std::vector<std::string>> copy;
};

std::optional<std::vector<std::string>> CopyRecord(const std::vector<std::filesystem::path>& sources)
{
    std::vector<std::string> lines;
    for (const auto& source : sources)
    {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(source, ec)) return {};
        const auto size = std::filesystem::file_size(source, ec);
        if (ec) return {};
        const auto time = std::filesystem::last_write_time(source, ec);
        if (ec) return {};
        auto path = Utf8(source);
        if (path.find_first_of("\r\n") != std::string::npos) return {};
        lines.push_back(std::to_string(size) + ' ' + std::to_string(static_cast<long long>(time.time_since_epoch().count())) + ' ' + path);
    }
    std::sort(lines.begin(), lines.end());
    return lines;
}

// Anything but a whole record, such as one cut short, reads as no finished build.
std::optional<BuildRecord> ReadBuildRecord(const std::filesystem::path& destination)
{
    std::ifstream input(destination / BuildMarkerName, std::ios::binary);
    if (!input) return {};
    std::vector<std::string> lines;
    for (std::string line; std::getline(input, line);) lines.push_back(line);
    if (input.bad() || lines.size() < 3 || lines.back() != "end") return {};
    BuildRecord record;
    const auto parse = [](std::string_view text, auto& value) {
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        return error == std::errc() && end == text.data() + text.size();
    };
    if (!lines[0].starts_with(RecordHeader) || !parse(std::string_view(lines[0]).substr(RecordHeader.size()), record.version))
        return {};
    if (lines[1] == "copy unknown") return lines.size() == 3 ? std::optional(record) : std::nullopt;
    size_t count = 0;
    if (!lines[1].starts_with("copy ") || !parse(std::string_view(lines[1]).substr(5), count) || lines.size() != count + 3)
        return {};
    record.copy.emplace(lines.begin() + 2, lines.end() - 1);
    return record;
}

bool WriteBuildRecord(const std::filesystem::path& destination, const BuildRecord& record)
{
    std::ostringstream text;
    text << RecordHeader << record.version << '\n';
    if (record.copy)
    {
        text << "copy " << record.copy->size() << '\n';
        for (const auto& line : *record.copy) text << line << '\n';
    }
    else
    {
        text << "copy unknown\n";
    }
    text << "end\n";
    const auto path = destination / BuildMarkerName;
    auto temporary = path;
    temporary += ".tmp";
    std::error_code ec;
    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output << text.str();
        output.close();
        if (!output)
        {
            std::filesystem::remove(temporary, ec);
            return false;
        }
    }
    std::filesystem::rename(temporary, path, ec);
    if (!ec) return true;
    std::filesystem::remove(temporary, ec);
    return false;
}
}
std::optional<Request> ParseArguments(int argc, char* const argv[])
{
    bool requested = false;
    for (int i = 1; i < argc; ++i)
        requested |= std::string_view(argv[i]) == "--prepare-content";
    if (!requested) return {};

    // One flag per disc and DLC slot, so a launcher passes each file the player picked on its own.
    // The scanner still tells the discs apart, so a disc in another disc's slot imports correctly.
    static constexpr std::array<std::string_view, 7> slots{
        "--disc1", "--disc2", "--disc3", "--disc4", "--dlc1", "--dlc2", "--dlc3"};
    std::set<std::string_view> slotsGiven;
    Request request;
    for (int i = 1; i < argc; ++i)
    {
        std::string_view argument(argv[i]);
        if (argument == "--prepare-content") continue;
        // --disc2=<path> is one argument, so a launcher can leave out a disc or DLC the player
        // didn't pick without leaving a flag behind that would take the next flag as its path.
        const auto equals = argument.find('=');
        const bool joined = equals != std::string_view::npos;
        std::string_view value = joined ? argument.substr(equals + 1) : std::string_view();
        if (joined) argument = argument.substr(0, equals);
        const bool slot = std::find(slots.begin(), slots.end(), argument) != slots.end();
        if (!slot && argument != "--source" && argument != "--destination")
            throw Error("Unknown content preparation argument: " + std::string(argument));
        if (slot && !slotsGiven.insert(argument).second)
            throw Error("Specify " + std::string(argument) + " only once");
        if (!joined)
        {
            if (++i == argc || std::string_view(argv[i]).starts_with("--"))
                throw Error("Missing path after " + std::string(argument));
            value = argv[i];
        }
        if (value.empty()) throw Error("Missing path after " + std::string(argument));
        const auto path = std::filesystem::absolute(std::filesystem::u8path(value)).lexically_normal();
        if (argument != "--destination")
        {
            request.sources.push_back(path);
            continue;
        }
        if (!request.destination.empty()) throw Error("Specify --destination only once");
        request.destination = path;
    }
    // No disc or DLC builds again from what the last setup kept in the destination.
    if (request.destination.empty())
        throw Error("Usage: --prepare-content [--disc1=<disc> --disc2=<disc> ... --dlc1=<package> ...] [--source <path> ...] --destination <game-folder>");
    return request;
}

int Run(const Request& request, const std::filesystem::path& executableDirectory,
        std::ostream& output, std::ostream& errors, const Cancelled& cancelled)
{
    namespace fs = std::filesystem;
    Signals signals;
    const auto stopped = [&] { return interrupted != 0 || (cancelled && cancelled()); };
    try
    {
        if (request.destination.empty()) throw Error("A destination is required");
        const auto& destination = request.destination;
        std::error_code ec;
        // Selecting an already imported installation only adopts its validated path.
        const bool adopt = request.sources.size() == 1 &&
            fs::equivalent(request.sources.front(), destination, ec) && !ec;
        // With keeps_copy the launcher leaves the discs out when the player no longer has them.
        const bool kept = request.sources.empty();
        if (kept && !fs::is_regular_file(destination / "disc1/default.xex", ec)) throw Error(NothingKept);
        fs::create_directories(destination, ec);
        if (ec) throw Error("Could not create destination: " + ec.message());
        DestinationLock lock(destination);

        const auto commitPath = [&] {
            std::string error;
            if (!WriteGamePath(executableDirectory, destination, error)) throw Error(error);
        };
        const auto previous = ReadBuildRecord(destination);
        const auto copy = kept || adopt ? std::optional<std::vector<std::string>>() : CopyRecord(request.sources);
        if (previous && previous->version == BuildVersion &&
            fs::is_regular_file(destination / "disc1/default.xex", ec) &&
            (kept || adopt || (copy && previous->copy == copy)))
        {
            commitPath();
            output << "progress 1 Already built\n" << std::flush;
            return 0;
        }
        // A build from what was kept is still a build of the copy the last one recorded.
        const BuildRecord built{BuildVersion, kept || adopt ? (previous ? previous->copy : std::nullopt) : copy};

        if (kept)
        {
            output << "progress 0 Checking the game files kept from the last setup\n" << std::flush;
            const auto existing = ScanSource(destination / "disc1", stopped);
            if (existing.discs.size() != 1 || existing.discs.front().disc != 1) throw Error(NothingKept);
            if (stopped()) throw Error("Content preparation cancelled", true);
            fs::remove(destination / BuildMarkerName, ec);
            commitPath();
        }
        else
        {
            output << "progress 0 Checking Lost Odyssey discs and DLC\n" << std::flush;
            const auto scan = ScanContent(request.sources, stopped, destination);
            // An unattended setup must not silently skip a broken selected disc or DLC.
            if (!scan.rejected.empty())
                throw Error("A source could not be imported: " + scan.rejected.front().second);
            if (std::none_of(scan.discs.begin(), scan.discs.end(), [](const DiscInfo& disc) { return disc.disc == 1; }))
            {
                if (!fs::is_regular_file(destination / "disc1/default.xex"))
                    throw Error("Disc 1 is required to prepare a playable installation");
                const auto existing = ScanSource(destination / "disc1", stopped);
                if (existing.discs.size() != 1 || existing.discs.front().disc != 1)
                    throw Error("Disc 1 is required to prepare a playable installation");
            }
            const auto commit = [&](const InstallResult&) {
                if (stopped()) throw Error("Content preparation cancelled", true);
                commitPath();
            };
            // Removed before anything is written, so a build cut short never looks finished.
            fs::remove(destination / BuildMarkerName, ec);
            if (adopt)
            {
                commit({});
            }
            else
            {
                double last = 0;
                const auto progress = [&](uint64_t done, uint64_t total, std::string_view label) {
                    const double fraction = total ? std::clamp(double(done) / double(total), 0.0, 1.0) : 0.0;
                    last = std::max(last, 0.05 + fraction * 0.90);
                    std::string text(label);
                    std::replace(text.begin(), text.end(), '\n', ' ');
                    std::replace(text.begin(), text.end(), '\r', ' ');
                    output << "progress " << last << ' ' << text << '\n' << std::flush;
                };
                const auto result = ReimportContent(scan, destination, progress, stopped, commit);
                if (!result.warning.empty()) errors << result.warning << '\n';
            }
        }
        // Written only once the build has finished. The game plays without it; the next run builds again.
        if (!WriteBuildRecord(destination, built))
            errors << "Could not record the finished build in " << BuildMarkerName << "; the next setup builds again\n";
        output << "progress 1 Content ready\n" << std::flush;
        return 0;
    }
    catch (const Error& error)
    {
        errors << error.what() << '\n';
        return error.cancelled() ? 3 : 1;
    }
    catch (const std::exception& error)
    {
        errors << error.what() << '\n';
        return 1;
    }
}
}
