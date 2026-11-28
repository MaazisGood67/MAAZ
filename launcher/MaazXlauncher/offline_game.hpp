#pragma once

#include "game_files.hpp"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace maazx {

struct LocalSource {
    std::filesystem::path root;
    std::filesystem::path versionJson;
    std::filesystem::path jar;
    std::filesystem::path assetIndex;
    std::filesystem::path objects;
};

struct PreparedGame {
    std::filesystem::path cache;
    std::filesystem::path assets;
    std::filesystem::path data;
    std::string version;
    std::string clientSha1;
    std::string assetIndexSha1;
    std::uint64_t assetObjects = 0;
};

struct PrepareProgress {
    std::string phase;
    std::string label;
    std::uint64_t done = 0;
    std::uint64_t total = 0;
};

using ProgressFn = std::function<void(const PrepareProgress&)>;

class OfflineGame {
public:
    OfflineGame(launcher::HttpClient& http, std::filesystem::path cacheRoot, launcher::DataTablesSource tables = launcher::builtinDataTables());

    static std::optional<LocalSource> findLocalSource(const std::filesystem::path& migurinthRoot, const std::string& version);

    launcher::Result<PreparedGame> prepare(const LocalSource& source, const std::string& version, const ProgressFn& progress, const std::atomic<bool>& cancel);

    launcher::Result<PreparedGame> useManual(const std::filesystem::path& folder);

    static bool isValidAssetsRoot(const std::filesystem::path& folder);

    static std::wstring offlineUuid(const std::wstring& name);
    static std::wstring quoteWindowsArg(const std::wstring& value);

private:
    launcher::HttpClient& http_;
    std::filesystem::path cacheRoot_;
    launcher::DataTablesSource tables_;
};

}
