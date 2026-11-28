#include "offline_game.hpp"

#include "game_files.hpp"
#include "http.hpp"
#include "sha1.hpp"
#include "util.hpp"

#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <system_error>
#include <vector>

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;
using maazx::LocalSource;
using maazx::OfflineGame;
using maazx::PreparedGame;
using maazx::PrepareProgress;

int g_failures = 0;

#define CHECK(condition)                                                                    \
    do {                                                                                    \
        if (!(condition)) {                                                                 \
            std::fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition);     \
            ++g_failures;                                                                   \
        }                                                                                   \
    } while (0)

class TempFolder {
public:
    explicit TempFolder(const std::string& name) {
        static std::atomic<unsigned> serial{0};
        root = fs::temp_directory_path() / ("maazx_offline_test_" + name + "_" + std::to_string(serial.fetch_add(1)));
        std::error_code ec;
        fs::remove_all(root, ec);
        fs::create_directories(root, ec);
    }

    ~TempFolder() {
        std::error_code ec;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
            fs::permissions(it->path(), fs::perms::owner_all, ec);
        }
        fs::remove_all(root, ec);
    }

    fs::path root;
};

void put(const fs::path& path, const std::string& bytes) {
    CHECK(launcher::writeFileAtomic(path, bytes));
}

std::string get(const fs::path& path) {
    std::string bytes;
    CHECK(launcher::readFile(path, bytes));
    return bytes;
}

std::uint32_t crc32(const std::string& data) {
    static const std::array<std::uint32_t, 256> table = [] {
        std::array<std::uint32_t, 256> values{};
        for (std::uint32_t i = 0; i < values.size(); ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            values[i] = c;
        }
        return values;
    }();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char b : data) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

std::string makeZip(const std::vector<std::pair<std::string, std::string>>& files) {
    std::string out;
    std::string central;
    const auto u16 = [](std::string& s, unsigned v) {
        s.push_back(static_cast<char>(v & 0xFF));
        s.push_back(static_cast<char>((v >> 8) & 0xFF));
    };
    const auto u32 = [&](std::string& s, std::uint32_t v) {
        u16(s, v & 0xFFFF);
        u16(s, v >> 16);
    };
    for (const auto& [name, data] : files) {
        const std::uint32_t offset = static_cast<std::uint32_t>(out.size());
        const std::uint32_t crc = crc32(data);
        u32(out, 0x04034b50);
        u16(out, 20);
        u16(out, 0);
        u16(out, 0);
        u16(out, 0);
        u16(out, 0);
        u32(out, crc);
        u32(out, static_cast<std::uint32_t>(data.size()));
        u32(out, static_cast<std::uint32_t>(data.size()));
        u16(out, static_cast<unsigned>(name.size()));
        u16(out, 0);
        out += name;
        out += data;
        u32(central, 0x02014b50);
        u16(central, 20);
        u16(central, 20);
        u16(central, 0);
        u16(central, 0);
        u16(central, 0);
        u16(central, 0);
        u32(central, crc);
        u32(central, static_cast<std::uint32_t>(data.size()));
        u32(central, static_cast<std::uint32_t>(data.size()));
        u16(central, static_cast<unsigned>(name.size()));
        u16(central, 0);
        u16(central, 0);
        u16(central, 0);
        u16(central, 0);
        u32(central, 0);
        u32(central, offset);
        central += name;
    }
    const std::uint32_t centralOffset = static_cast<std::uint32_t>(out.size());
    out += central;
    u32(out, 0x06054b50);
    u16(out, 0);
    u16(out, 0);
    u16(out, static_cast<unsigned>(files.size()));
    u16(out, static_cast<unsigned>(files.size()));
    u32(out, static_cast<std::uint32_t>(central.size()));
    u32(out, centralOffset);
    u16(out, 0);
    return out;
}

class FakeHttp final : public launcher::HttpClient {
public:
    void on(const std::string& url, launcher::HttpResponse response) { replies_[url] = {std::move(response)}; }

    int calls() const { return calls_; }

    launcher::HttpResponse request(const std::string&, const std::string& url, const launcher::HttpHeaders&, const std::string&) override {
        ++calls_;
        return next(url);
    }

    launcher::HttpResponse download(const std::string& url, const fs::path& to, const std::function<void(std::uint64_t, std::uint64_t)>& progress,
                                    const std::atomic<bool>* cancel) override {
        ++calls_;
        if (cancel != nullptr && cancel->load()) {
            launcher::HttpResponse cancelled;
            cancelled.error = "cancelled";
            return cancelled;
        }
        launcher::HttpResponse response = next(url);
        if (response.ok()) {
            put(to, response.body);
            if (progress) progress(response.body.size(), response.body.size());
        }
        return response;
    }

private:
    launcher::HttpResponse next(const std::string& url) {
        const auto it = replies_.find(url);
        if (it == replies_.end()) {
            launcher::HttpResponse missing;
            missing.error = "unexpected network request";
            return missing;
        }
        return it->second.front();
    }

    int calls_ = 0;
    std::map<std::string, std::vector<launcher::HttpResponse>> replies_;
};

constexpr std::array<const char*, 8> kRequiredAssets = {
    "minecraft/textures/gui/title/minecraft.png",
    "minecraft/textures/gui/title/edition.png",
    "minecraft/textures/gui/title/background/panorama_0.png",
    "minecraft/textures/gui/sprites/widget/button.png",
    "minecraft/textures/font/ascii.png",
    "minecraft/font/default.json",
    "minecraft/lang/en_us.json",
    "minecraft/texts/splashes.txt",
};

void makeRequiredAssets(const fs::path& assets) {
    for (const char* name : kRequiredAssets) put(assets / name, std::string("asset:") + name);
}

void makeCompleteGame(const fs::path& folder) {
    makeRequiredAssets(folder / "assets");
    std::error_code ec;
    fs::create_directories(folder / "data" / "minecraft", ec);
    CHECK(!ec);
    for (const std::string& name : launcher::GameFiles::dataTableFiles()) put(folder / name, std::string("table:") + name);
}

struct Fixture {
    explicit Fixture(const std::string& name) : temp(name) {
        meta = temp.root / "meta";
        versionDir = meta / "versions" / "26.3";
        assetIndexPath = meta / "assets" / "indexes" / "30.json";
        objectsRoot = meta / "assets" / "objects";

        std::vector<std::pair<std::string, std::string>> jarFiles;
        for (const char* name : kRequiredAssets) jarFiles.emplace_back(std::string("assets/") + name, std::string("jar:") + name);
        jarFiles.emplace_back("assets/minecraft/textures/block/stone.png", "stone");
        jarFiles.emplace_back("data/minecraft/tags/block/test.json", "{\"values\":[]}");
        jarFiles.emplace_back("assets/../escaped-jar.txt", "bad");
        jarFiles.emplace_back("data/../../escaped-data.txt", "bad");
        jarFiles.emplace_back("assets//double-slash.txt", "bad");
        jarFiles.emplace_back("assets/minecraft/../../escaped-deep.txt", "bad");
        jarFiles.emplace_back("net/minecraft/Main.class", "CAFEBABE");
        jarFiles.emplace_back("META-INF/MANIFEST.MF", "manifest");
        jar = makeZip(jarFiles);
        jarSha1 = launcher::sha1Hex(jar);

        const std::string sound = "OGGDATA";
        const std::string language = "{\"hello\":\"hallo\"}";
        const std::string soundHash = launcher::sha1Hex(sound);
        const std::string languageHash = launcher::sha1Hex(language);
        objects[soundHash] = sound;
        objects[languageHash] = language;
        for (const auto& [hash, bytes] : objects) put(objectsRoot / hash.substr(0, 2) / hash, bytes);

        json index;
        index["objects"]["minecraft/sounds/test.ogg"] = {{"hash", soundHash}, {"size", sound.size()}};
        index["objects"]["minecraft/lang/de_de.json"] = {{"hash", languageHash}, {"size", language.size()}};
        index["objects"]["minecraft/../escaped-index.txt"] = {{"hash", soundHash}, {"size", sound.size()}};
        index["objects"]["minecraft//double-slash.txt"] = {{"hash", soundHash}, {"size", sound.size()}};
        index["objects"]["icons/icon_16x16.png"] = {{"hash", soundHash}, {"size", sound.size()}};
        index["objects"]["minecraft/invalid-hash.bin"] = {{"hash", std::string(40, 'g')}, {"size", 1}};
        indexText = index.dump();
        indexSha1 = launcher::sha1Hex(indexText);

        json version;
        version["id"] = "26.3";
        version["downloads"]["client"] = {{"url", "https://example.invalid/client.jar"}, {"sha1", jarSha1}, {"size", jar.size()}};
        version["assetIndex"] = {{"id", "30"}, {"url", "https://example.invalid/index.json"}, {"sha1", indexSha1}, {"size", indexText.size()}};
        versionText = version.dump();

        put(versionDir / "26.3.json", versionText);
        put(versionDir / "26.3.jar", jar);
        put(assetIndexPath, indexText);

        std::vector<std::pair<std::string, std::string>> tableFiles;
        for (const std::string& name : launcher::GameFiles::dataTableFiles()) tableFiles.emplace_back(name, std::string("table:") + name);
        tableFiles.emplace_back("not-a-table.txt", "bad");
        const std::string tablesZip = makeZip(tableFiles);
        tables = {"https://tables.example/falcon-data-26.3.zip", launcher::sha256Hex(tablesZip), tablesZip.size()};
        launcher::HttpResponse response;
        response.status = 200;
        response.body = tablesZip;
        http.on(tables.url, std::move(response));
    }

    TempFolder temp;
    FakeHttp http;
    fs::path meta;
    fs::path versionDir;
    fs::path assetIndexPath;
    fs::path objectsRoot;
    std::map<std::string, std::string> objects;
    std::string jar;
    std::string jarSha1;
    std::string indexText;
    std::string indexSha1;
    std::string versionText;
    launcher::DataTablesSource tables;
};

void test_detection() {
    Fixture fixture("detection");
    const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
    CHECK(source.has_value());
    if (source) {
        CHECK(source->root == fixture.meta);
        CHECK(source->versionJson == fixture.versionDir / "26.3.json");
        CHECK(source->jar == fixture.versionDir / "26.3.jar");
        CHECK(source->assetIndex == fixture.assetIndexPath);
        CHECK(source->objects == fixture.objectsRoot);
    }
    CHECK(!OfflineGame::findLocalSource(fixture.meta, "../26.3"));
    CHECK(!OfflineGame::findLocalSource(fixture.meta, "missing"));

    fs::path saved;
    std::string bytes;
    for (const fs::path& missing : {fs::path(fixture.versionDir / "26.3.json"), fs::path(fixture.versionDir / "26.3.jar"), fs::path(fixture.assetIndexPath)}) {
        saved = missing;
        bytes = get(saved);
        fs::rename(saved, saved.string() + ".saved");
        CHECK(!OfflineGame::findLocalSource(fixture.meta, "26.3"));
        fs::rename(saved.string() + ".saved", saved);
        CHECK(get(saved) == bytes);
    }
    saved = fixture.objectsRoot;
    fs::rename(saved, saved.string() + ".saved");
    CHECK(!OfflineGame::findLocalSource(fixture.meta, "26.3"));
    fs::rename(saved.string() + ".saved", saved);
    CHECK(fs::is_directory(saved));

    put(fixture.versionDir / "26.3.json", "not json");
    CHECK(!OfflineGame::findLocalSource(fixture.meta, "26.3"));
    put(fixture.versionDir / "26.3.json", R"({"assetIndex":{}})");
    CHECK(!OfflineGame::findLocalSource(fixture.meta, "26.3"));
    put(fixture.versionDir / "26.3.json", R"({"assetIndex":{"id":"../30"}})");
    CHECK(!OfflineGame::findLocalSource(fixture.meta, "26.3"));
}

void test_prepare_and_idempotence() {
    Fixture fixture("prepare");
    const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
    CHECK(source.has_value());
    if (!source) return;
    OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
    std::atomic<bool> cancel{false};
    std::vector<PrepareProgress> progress;
    const auto first = game.prepare(*source, "26.3", [&](const PrepareProgress& p) { progress.push_back(p); }, cancel);
    CHECK(first.ok());
    if (!first.ok()) {
        std::fprintf(stderr, "  prepare said: %s\n", first.error.message.c_str());
        return;
    }
    const fs::path cache = fixture.temp.root / "cache" / "26.3";
    CHECK(first->cache == cache);
    CHECK(first->assets == cache / "assets");
    CHECK(first->data == cache);
    CHECK(first->version == "26.3");
    CHECK(first->clientSha1 == fixture.jarSha1);
    CHECK(first->assetIndexSha1 == fixture.indexSha1);
    CHECK(first->assetObjects == 2);
    CHECK(launcher::GameFiles(fixture.http, fixture.temp.root / "cache", fixture.tables).hasTables("26.3"));
    CHECK(get(cache / "asset-index.json") == fixture.indexText);
    CHECK(get(cache / "assets/minecraft/textures/font/ascii.png") == std::string("jar:") + kRequiredAssets[4]);
    CHECK(get(cache / "assets/minecraft/sounds/test.ogg") == "OGGDATA");
    CHECK(get(cache / "assets/minecraft/lang/de_de.json") == "{\"hello\":\"hallo\"}");
    CHECK(fs::is_directory(cache / "data/minecraft"));
    CHECK(!fs::exists(cache / "escaped-jar.txt"));
    CHECK(!fs::exists(cache / "escaped-data.txt"));
    CHECK(!fs::exists(cache / "double-slash.txt"));
    CHECK(!fs::exists(cache / "escaped-deep.txt"));
    CHECK(!fs::exists(cache / "net"));
    CHECK(!fs::exists(cache / "META-INF"));
    CHECK(!fs::exists(cache / "assets/escaped-index.txt"));
    CHECK(!fs::exists(cache / "assets/icons"));
    CHECK(!fs::exists(cache / "assets/minecraft/invalid-hash.bin"));
    CHECK(!fs::exists(cache / "not-a-table.txt"));
    CHECK(fs::exists(cache / "installed.json"));
    CHECK(!progress.empty() && progress.front().phase == "verify" && progress.back().phase == "done");
    CHECK(std::any_of(progress.begin(), progress.end(), [](const PrepareProgress& p) { return p.phase == "extract"; }));
    CHECK(std::any_of(progress.begin(), progress.end(), [](const PrepareProgress& p) { return p.phase == "assets" && p.done == 2 && p.total == 2; }));
    CHECK(std::any_of(progress.begin(), progress.end(), [](const PrepareProgress& p) { return p.phase == "tables"; }));

    const fs::path readOnlyAsset = cache / "assets/minecraft/textures/font/ascii.png";
    const fs::path readOnlyObject = cache / "assets/minecraft/sounds/test.ogg";
    std::error_code ec;
    fs::permissions(readOnlyAsset, fs::perms::owner_read, ec);
    CHECK(!ec);
    fs::permissions(readOnlyObject, fs::perms::owner_read, ec);
    CHECK(!ec);
    const int callsBefore = fixture.http.calls();
    put(source->objects / launcher::sha1Hex("OGGDATA").substr(0, 2) / launcher::sha1Hex("OGGDATA"), "corrupt source");
    const auto second = game.prepare(*source, "26.3", {}, cancel);
    CHECK(second.ok());
    CHECK(fixture.http.calls() == callsBefore);
    fs::permissions(readOnlyAsset, fs::perms::owner_all, ec);
    fs::permissions(readOnlyObject, fs::perms::owner_all, ec);
    CHECK(get(readOnlyAsset) == std::string("jar:") + kRequiredAssets[4]);
    CHECK(get(readOnlyObject) == "OGGDATA");
    for (fs::recursive_directory_iterator it(cache, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) {
        CHECK(it->path().extension() != ".part");
    }
}

void test_repairs_corrupt_and_missing_files() {
    Fixture fixture("repair");
    const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
    CHECK(source.has_value());
    if (!source) return;
    OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
    std::atomic<bool> cancel{false};
    CHECK(game.prepare(*source, "26.3", {}, cancel).ok());
    const fs::path cache = fixture.temp.root / "cache" / "26.3";
    put(cache / "assets/minecraft/sounds/test.ogg", "corrupt");
    fs::remove(cache / "assets/minecraft/textures/font/ascii.png");
    put(cache / "asset-index.json", "corrupt");
    const int callsBefore = fixture.http.calls();
    const auto repaired = game.prepare(*source, "26.3", {}, cancel);
    CHECK(repaired.ok());
    CHECK(fixture.http.calls() == callsBefore);
    CHECK(get(cache / "assets/minecraft/sounds/test.ogg") == "OGGDATA");
    CHECK(get(cache / "assets/minecraft/textures/font/ascii.png") == std::string("jar:") + kRequiredAssets[4]);
    CHECK(get(cache / "asset-index.json") == fixture.indexText);
}

void test_optional_checksums() {
    Fixture fixture("optional-checksums");
    json version = json::parse(fixture.versionText);
    version["downloads"]["client"].erase("sha1");
    version["assetIndex"].erase("sha1");
    put(fixture.versionDir / "26.3.json", version.dump());
    const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
    CHECK(source.has_value());
    if (!source) return;
    OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
    std::atomic<bool> cancel{false};
    const auto result = game.prepare(*source, "26.3", {}, cancel);
    CHECK(result.ok());
    if (result.ok()) {
        CHECK(result->clientSha1 == fixture.jarSha1);
        CHECK(result->assetIndexSha1 == fixture.indexSha1);
    }
}

void test_reserialized_index_recovery() {
    const auto indexUrl = [](const Fixture& fixture) {
        return json::parse(fixture.versionText)["assetIndex"]["url"].get<std::string>();
    };
    {
        Fixture fixture("index-reserialized");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        const std::string reserialized = json::parse(fixture.indexText).dump(2);
        CHECK(reserialized != fixture.indexText);
        put(source->assetIndex, reserialized);
        launcher::HttpResponse official;
        official.status = 200;
        official.body = fixture.indexText;
        fixture.http.on(indexUrl(fixture), std::move(official));

        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto first = game.prepare(*source, "26.3", {}, cancel);
        CHECK(first.ok());
        if (first.ok()) {
            CHECK(first->assetIndexSha1 == fixture.indexSha1);
            CHECK(get(first->cache / "asset-index.json") == fixture.indexText);
        }
        const int callsBefore = fixture.http.calls();
        const auto second = game.prepare(*source, "26.3", {}, cancel);
        CHECK(second.ok());
        CHECK(fixture.http.calls() == callsBefore);
    }
    {
        Fixture fixture("index-changed");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        json changed = json::parse(fixture.indexText);
        changed["objects"]["minecraft/sounds/test.ogg"]["hash"] = std::string(40, 'a');
        put(source->assetIndex, changed.dump(2));
        launcher::HttpResponse official;
        official.status = 200;
        official.body = fixture.indexText;
        fixture.http.on(indexUrl(fixture), std::move(official));
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "corrupt");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
    {
        Fixture fixture("index-unavailable");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        put(source->assetIndex, json::parse(fixture.indexText).dump(2));
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "network");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
    {
        Fixture fixture("index-bad-official");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        put(source->assetIndex, json::parse(fixture.indexText).dump(2));
        launcher::HttpResponse official;
        official.status = 200;
        official.body = fixture.indexText + "tampered";
        fixture.http.on(indexUrl(fixture), std::move(official));
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "corrupt");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
}

void test_checksum_and_source_failures() {
    {
        Fixture fixture("bad-jar");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        put(source->jar, fixture.jar + "tampered");
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "corrupt");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
    {
        Fixture fixture("bad-index");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        put(source->assetIndex, fixture.indexText + "tampered");
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "corrupt");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
    {
        Fixture fixture("bad-object");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        const std::string hash = launcher::sha1Hex("OGGDATA");
        put(source->objects / hash.substr(0, 2) / hash, "corrupt");
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "corrupt");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
    {
        Fixture fixture("missing-object");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        const std::string hash = launcher::sha1Hex("OGGDATA");
        fs::remove(source->objects / hash.substr(0, 2) / hash);
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{false};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "missing_source");
        CHECK(!fs::exists(fixture.temp.root / "cache/26.3/installed.json"));
    }
    {
        Fixture fixture("cancelled");
        const auto source = OfflineGame::findLocalSource(fixture.meta, "26.3");
        CHECK(source.has_value());
        if (!source) return;
        OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
        std::atomic<bool> cancel{true};
        const auto result = game.prepare(*source, "26.3", {}, cancel);
        CHECK(!result.ok() && result.error.code == "cancelled");
        CHECK(fixture.http.calls() == 0);
    }
}

void test_manual_folder() {
    Fixture fixture("manual");
    const fs::path folder = fixture.temp.root / "manual-game";
    makeCompleteGame(folder);
    put(folder / "installed.json", json{{"id", "26.3"}, {"clientSha1", std::string(40, 'a')}, {"assetIndexSha1", std::string(40, 'b')}, {"assets", 7}}.dump());
    OfflineGame game(fixture.http, fixture.temp.root / "cache", fixture.tables);
    for (const fs::path& selected : {folder, folder / "assets", folder / "assets/minecraft"}) {
        CHECK(OfflineGame::isValidAssetsRoot(selected));
        const auto result = game.useManual(selected);
        CHECK(result.ok());
        if (result.ok()) {
            CHECK(result->cache == folder);
            CHECK(result->assets == folder / "assets");
            CHECK(result->data == folder);
            CHECK(result->version == "26.3");
            CHECK(result->clientSha1 == std::string(40, 'a'));
            CHECK(result->assetIndexSha1 == std::string(40, 'b'));
            CHECK(result->assetObjects == 7);
        }
    }
    CHECK(fixture.http.calls() == 0);

    const fs::path assetsOnly = fixture.temp.root / "assets-only";
    makeRequiredAssets(assetsOnly);
    CHECK(OfflineGame::isValidAssetsRoot(assetsOnly));
    const auto missingData = game.useManual(assetsOnly);
    CHECK(!missingData.ok() && missingData.error.code == "missing_data");
    CHECK(missingData.error.message.find("complete") != std::string::npos && missingData.error.message.find("tables") != std::string::npos);

    const fs::path incomplete = fixture.temp.root / "incomplete";
    makeCompleteGame(incomplete);
    fs::remove(incomplete / "facts.json");
    CHECK(!game.useManual(incomplete).ok());
    CHECK(!game.useManual(fixture.temp.root / "does-not-exist").ok());
    const fs::path badAssets = fixture.temp.root / "bad-assets";
    makeCompleteGame(badAssets);
    fs::remove(badAssets / "assets/minecraft/lang/en_us.json");
    CHECK(!game.useManual(badAssets).ok());
}

void test_asset_validation() {
    TempFolder temp("asset-validation");
    const fs::path assets = temp.root / "assets";
    makeRequiredAssets(assets);
    CHECK(OfflineGame::isValidAssetsRoot(assets));
    CHECK(OfflineGame::isValidAssetsRoot(assets / "minecraft"));
    for (const char* name : kRequiredAssets) {
        const fs::path file = assets / name;
        const std::string bytes = get(file);
        fs::remove(file);
        CHECK(!OfflineGame::isValidAssetsRoot(assets));
        put(file, bytes);
    }
    const fs::path empty = temp.root / "empty";
    fs::create_directories(empty / "minecraft");
    CHECK(!OfflineGame::isValidAssetsRoot(empty));
}

void test_uuid_fixtures() {
    CHECK(OfflineGame::offlineUuid(L"MaazX67") == L"b432445d-4c97-3fc3-8c80-28efc1a97599");
    CHECK(OfflineGame::offlineUuid(L"Steve") == L"5627dd98-e6be-3c21-b8a8-e92344183641");
    CHECK(OfflineGame::offlineUuid(L"Notch") == L"b50ad385-829d-3141-a216-7e7d7539ba7f");
}

void test_windows_quoting() {
    CHECK(OfflineGame::quoteWindowsArg(L"") == L"\"\"");
    CHECK(OfflineGame::quoteWindowsArg(L"simple") == L"simple");
    CHECK(OfflineGame::quoteWindowsArg(L"two words") == L"\"two words\"");
    CHECK(OfflineGame::quoteWindowsArg(L"a\"b") == L"\"a\\\"b\"");
    CHECK(OfflineGame::quoteWindowsArg(L"C:\\folder\\") == L"C:\\folder\\");
    CHECK(OfflineGame::quoteWindowsArg(L"C:\\my folder\\") == L"\"C:\\my folder\\\\\"");
#ifdef _WIN32
    const std::vector<std::wstring> values = {
        L"", L"simple", L"two words", L"tab\tvalue", L"a\"b", L"C:\\folder\\", L"\\", L"\\\\\"", L"space \\", L"space \\\" quote", L"MaazX67", L"M\u00e4az \u6e38\u620f",
    };
    std::wstring command = OfflineGame::quoteWindowsArg(L"program.exe");
    for (const std::wstring& value : values) command += L" " + OfflineGame::quoteWindowsArg(value);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(command.c_str(), &argc);
    CHECK(argv != nullptr && argc == static_cast<int>(values.size() + 1));
    if (argv != nullptr) {
        if (argc == static_cast<int>(values.size() + 1)) {
            for (std::size_t i = 0; i < values.size(); ++i) CHECK(std::wstring(argv[i + 1]) == values[i]);
        }
        LocalFree(argv);
    }
#endif
}

}

int main() {
    std::printf("maazx offline tests\n");
    test_detection();
    test_prepare_and_idempotence();
    test_repairs_corrupt_and_missing_files();
    test_optional_checksums();
    test_reserialized_index_recovery();
    test_checksum_and_source_failures();
    test_manual_folder();
    test_asset_validation();
    test_uuid_fixtures();
    test_windows_quoting();
    if (g_failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("all maazx offline tests passed\n");
    return 0;
}
