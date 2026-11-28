#include "offline_game.hpp"

#include "falcon/assets/zip_archive.hpp"
#include "sha1.hpp"
#include "util.hpp"

#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <windows.h>
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace maazx {
namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;
using launcher::GameFiles;
using launcher::Result;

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

json parseJson(const std::string& text) { return json::parse(text, nullptr, false); }

std::string stringOf(const json& value, const char* key) {
    const auto it = value.find(key);
    return it != value.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::uint64_t numberOf(const json& value, const char* key) {
    const auto it = value.find(key);
    return it != value.end() && it->is_number_unsigned() ? it->get<std::uint64_t>() : 0;
}

std::string pathText(const fs::path& path) { return launcher::narrow(path.wstring()); }

bool validSha1(std::string value) {
    if (value.size() != 40) return false;
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

bool reservedWindowsName(const std::string& part) {
    std::string base = part.substr(0, part.find('.'));
    for (char& c : base) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'A' + 'a');
    }
    if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL" || base == "CONIN$" || base == "CONOUT$") return true;
    if (base.size() == 4 && (base.rfind("COM", 0) == 0 || base.rfind("LPT", 0) == 0) && base[3] >= '1' && base[3] <= '9') return true;
    return false;
}

bool safeWindowsRelativePath(std::string_view path) {
    if (!GameFiles::isSafeRelativePath(path)) return false;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = path.find('/', start);
        const std::string_view part = path.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
        if (part.empty() || part.back() == '.' || part.back() == ' ') return false;
        for (const unsigned char c : part) {
            if (c < 32 || c == '<' || c == '>' || c == '"' || c == '|' || c == '?' || c == '*') return false;
        }
        if (reservedWindowsName(std::string(part))) return false;
        if (end == std::string_view::npos) break;
        start = end + 1;
    }
    return true;
}

bool safeComponent(std::string_view value) {
    return !value.empty() && value.size() <= 255 && GameFiles::isSafeRelativePath(value) && safeWindowsRelativePath(value);
}

bool isWithin(const fs::path& root, const fs::path& candidate) {
    auto r = root.begin();
    auto c = candidate.begin();
    for (; r != root.end(); ++r, ++c) {
        if (c == candidate.end() || *r != *c) return false;
    }
    return true;
}

std::optional<fs::path> safeDestination(const fs::path& root, std::string_view relative) {
    if (!safeWindowsRelativePath(relative)) return std::nullopt;
    std::error_code ec;
    const fs::path base = fs::weakly_canonical(root, ec);
    if (ec) return std::nullopt;
    const fs::path candidate = base / fs::path(launcher::widen(relative));
    const fs::path canonical = fs::weakly_canonical(candidate, ec);
    if (ec || !isWithin(base, canonical)) return std::nullopt;
    return candidate;
}

void report(const ProgressFn& progress, std::string phase, std::string label, std::uint64_t done = 0, std::uint64_t total = 0) {
    if (progress) progress({std::move(phase), std::move(label), done, total});
}

bool removeStale(const fs::path& path) {
    std::error_code ec;
    if (!fs::exists(path, ec) && !fs::is_symlink(path, ec)) return true;
    fs::permissions(path, fs::perms::owner_all, ec);
    fs::remove_all(path, ec);
    return !fs::exists(path, ec) && !fs::is_symlink(path, ec);
}

bool replaceFile(const fs::path& part, const fs::path& destination, std::string& why) {
    std::error_code ec;
#ifdef _WIN32
    if (MoveFileExW(part.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    if (fs::is_regular_file(destination, ec)) {
        fs::permissions(destination, fs::perms::owner_all, ec);
        if (MoveFileExW(part.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    }
#else
    fs::rename(part, destination, ec);
    if (!ec) return true;
#endif
    why = "Cannot replace " + pathText(destination) + ".";
    return false;
}

bool writeStaged(const fs::path& destination, std::string_view bytes, std::string& why) {
    std::error_code ec;
    fs::create_directories(destination.parent_path(), ec);
    if (ec) {
        why = "Cannot create " + pathText(destination.parent_path()) + ".";
        return false;
    }
    fs::path part = destination;
    part += ".part";
    if (!removeStale(part)) {
        why = "Cannot remove the incomplete file " + pathText(part) + ".";
        return false;
    }
    if (!launcher::writeFileAtomic(part, bytes)) {
        why = "Cannot write " + pathText(destination) + " (is the disk full?).";
        removeStale(part);
        return false;
    }
    if (!replaceFile(part, destination, why)) {
        removeStale(part);
        return false;
    }
    return true;
}

bool fileMatchesBytes(const fs::path& path, const std::vector<unsigned char>& bytes) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec) || fs::file_size(path, ec) != bytes.size() || ec) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::array<char, 65536> buffer{};
    std::size_t offset = 0;
    while (in) {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize count = in.gcount();
        if (count < 0 || static_cast<std::size_t>(count) > bytes.size() - offset) return false;
        for (std::streamsize i = 0; i < count; ++i) {
            if (static_cast<unsigned char>(buffer[static_cast<std::size_t>(i)]) != bytes[offset + static_cast<std::size_t>(i)]) return false;
        }
        offset += static_cast<std::size_t>(count);
    }
    return in.eof() && offset == bytes.size();
}

bool codeEntry(std::string_view name) {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos) return false;
    std::string extension(name.substr(dot + 1));
    for (char& c : extension) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return extension == "class" || extension == "java" || extension == "kt" || extension == "c" || extension == "cc" || extension == "cpp" ||
           extension == "cxx" || extension == "h" || extension == "hpp" || extension == "cs";
}

bool copyVerified(const fs::path& source, const fs::path& destination, const std::string& expectedHash, const std::atomic<bool>& cancel,
                  bool& cancelled, std::string& why) {
    cancelled = false;
    std::error_code ec;
    fs::create_directories(destination.parent_path(), ec);
    if (ec) {
        why = "Cannot create " + pathText(destination.parent_path()) + ".";
        return false;
    }
    fs::path part = destination;
    part += ".part";
    if (!removeStale(part)) {
        why = "Cannot remove the incomplete file " + pathText(part) + ".";
        return false;
    }
    std::ifstream in(source, std::ios::binary);
    if (!in) {
        why = "Cannot read the local asset object " + pathText(source) + ".";
        return false;
    }
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!out) {
        why = "Cannot write " + pathText(destination) + " (is the disk full?).";
        return false;
    }
    std::array<char, 65536> buffer{};
    while (in) {
        if (cancel.load()) {
            cancelled = true;
            out.close();
            removeStale(part);
            return false;
        }
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize count = in.gcount();
        if (count > 0) out.write(buffer.data(), count);
        if (!out) break;
    }
    out.close();
    if (cancelled) return false;
    if (!in.eof() || in.bad() || !out) {
        why = "Could not copy the local asset object " + pathText(source) + ".";
        removeStale(part);
        return false;
    }
    if (cancel.load()) {
        cancelled = true;
        removeStale(part);
        return false;
    }
    if (launcher::sha1FileHex(part) != expectedHash) {
        why = "The local asset object changed while it was being copied.";
        removeStale(part);
        return false;
    }
    if (!replaceFile(part, destination, why)) {
        removeStale(part);
        return false;
    }
    if (launcher::sha1FileHex(destination) != expectedHash) {
        why = "The copied asset object did not match its checksum.";
        return false;
    }
    return true;
}

std::optional<fs::path> normalizeAssetsRoot(const fs::path& folder) {
    std::error_code ec;
    const fs::path path = fs::absolute(folder, ec).lexically_normal();
    if (ec || !fs::is_directory(path, ec)) return std::nullopt;
    if (fs::is_directory(path / "assets" / "minecraft", ec)) return path / "assets";
    if (path.filename() == "minecraft" && fs::is_directory(path / "textures", ec)) return path.parent_path();
    if (fs::is_directory(path / "minecraft", ec)) return path;
    return std::nullopt;
}

bool assetsValid(const fs::path& assets) {
    std::error_code ec;
    if (!fs::is_directory(assets / "minecraft", ec)) return false;
    for (const char* name : kRequiredAssets) {
        if (!fs::is_regular_file(assets / name, ec)) return false;
    }
    return true;
}

std::optional<std::string> expectedChecksum(const json& owner, const char* key, bool& invalid) {
    invalid = false;
    if (!owner.is_object()) return std::nullopt;
    const auto it = owner.find(key);
    if (it == owner.end()) return std::nullopt;
    if (!it->is_string()) {
        invalid = true;
        return std::nullopt;
    }
    std::string value = it->get<std::string>();
    if (value.empty()) return std::nullopt;
    if (!validSha1(value)) {
        invalid = true;
        return std::nullopt;
    }
    for (char& c : value) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return value;
}

std::uint32_t rotateLeft(std::uint32_t value, unsigned count) { return (value << count) | (value >> (32 - count)); }

std::array<unsigned char, 16> md5(const std::vector<unsigned char>& input) {
    static constexpr std::array<std::uint32_t, 64> shifts = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21,
    };
    static constexpr std::array<std::uint32_t, 64> constants = {
        0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu, 0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
        0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu, 0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
        0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau, 0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
        0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu, 0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
        0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu, 0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
        0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u, 0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
        0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u, 0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
        0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u, 0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u,
    };
    std::vector<unsigned char> message = input;
    const std::uint64_t bitLength = static_cast<std::uint64_t>(message.size()) * 8u;
    message.push_back(0x80);
    while (message.size() % 64 != 56) message.push_back(0);
    for (unsigned i = 0; i < 8; ++i) message.push_back(static_cast<unsigned char>(bitLength >> (i * 8)));

    std::uint32_t a0 = 0x67452301u;
    std::uint32_t b0 = 0xefcdab89u;
    std::uint32_t c0 = 0x98badcfeu;
    std::uint32_t d0 = 0x10325476u;
    for (std::size_t offset = 0; offset < message.size(); offset += 64) {
        std::array<std::uint32_t, 16> words{};
        for (unsigned i = 0; i < 16; ++i) {
            const std::size_t at = offset + i * 4;
            words[i] = static_cast<std::uint32_t>(message[at]) | (static_cast<std::uint32_t>(message[at + 1]) << 8) |
                       (static_cast<std::uint32_t>(message[at + 2]) << 16) | (static_cast<std::uint32_t>(message[at + 3]) << 24);
        }
        std::uint32_t a = a0;
        std::uint32_t b = b0;
        std::uint32_t c = c0;
        std::uint32_t d = d0;
        for (unsigned i = 0; i < 64; ++i) {
            std::uint32_t f = 0;
            unsigned g = 0;
            if (i < 16) {
                f = (b & c) | (~b & d);
                g = i;
            } else if (i < 32) {
                f = (d & b) | (~d & c);
                g = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = b ^ c ^ d;
                g = (3 * i + 5) % 16;
            } else {
                f = c ^ (b | ~d);
                g = (7 * i) % 16;
            }
            const std::uint32_t oldD = d;
            d = c;
            c = b;
            b += rotateLeft(a + f + constants[i] + words[g], shifts[i]);
            a = oldD;
        }
        a0 += a;
        b0 += b;
        c0 += c;
        d0 += d;
    }
    const std::array<std::uint32_t, 4> state = {a0, b0, c0, d0};
    std::array<unsigned char, 16> digest{};
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) digest[i * 4 + j] = static_cast<unsigned char>(state[i] >> (j * 8));
    }
    return digest;
}

}

OfflineGame::OfflineGame(launcher::HttpClient& http, fs::path cacheRoot, launcher::DataTablesSource tables)
    : http_(http), cacheRoot_(std::move(cacheRoot)), tables_(std::move(tables)) {}

std::optional<LocalSource> OfflineGame::findLocalSource(const fs::path& migurinthRoot, const std::string& version) {
    if (!safeComponent(version)) return std::nullopt;
    std::error_code ec;
    const fs::path versionDir = migurinthRoot / "versions" / fs::path(launcher::widen(version));
    const fs::path versionJson = versionDir / (version + ".json");
    const fs::path jar = versionDir / (version + ".jar");
    if (!fs::is_regular_file(versionJson, ec) || !fs::is_regular_file(jar, ec)) return std::nullopt;
    std::string text;
    if (!launcher::readFile(versionJson, text)) return std::nullopt;
    const json description = parseJson(text);
    if (description.is_discarded() || !description.is_object() || !description.contains("assetIndex") || !description["assetIndex"].is_object()) return std::nullopt;
    const std::string indexId = stringOf(description["assetIndex"], "id");
    if (!safeComponent(indexId)) return std::nullopt;
    const fs::path assetIndex = migurinthRoot / "assets" / "indexes" / fs::path(launcher::widen(indexId + ".json"));
    const fs::path objects = migurinthRoot / "assets" / "objects";
    if (!fs::is_regular_file(assetIndex, ec) || !fs::is_directory(objects, ec)) return std::nullopt;
    return LocalSource{migurinthRoot, versionJson, jar, assetIndex, objects};
}

Result<PreparedGame> OfflineGame::prepare(const LocalSource& source, const std::string& version, const ProgressFn& progress,
                                          const std::atomic<bool>& cancel) {
    using R = Result<PreparedGame>;
    if (!safeComponent(version)) return R::fail("invalid_version", "The Minecraft version name is not a safe folder name.");
    if (cancel.load()) return R::fail("cancelled", "Cancelled.");
    const fs::path cache = cacheRoot_ / fs::path(launcher::widen(version));
    std::error_code ec;
    fs::create_directories(cache, ec);
    if (ec) return R::fail("disk", "Cannot create " + pathText(cache) + ".");
    if (!removeStale(cache / "installed.json")) return R::fail("disk", "Cannot remove the old installation marker.");
    if (cancel.load()) return R::fail("cancelled", "Cancelled.");

    report(progress, "verify", "Checking the local Minecraft files", 0, 2);
    if (!fs::is_regular_file(source.versionJson, ec) || !fs::is_regular_file(source.jar, ec) || !fs::is_regular_file(source.assetIndex, ec) ||
        !fs::is_directory(source.objects, ec)) {
        return R::fail("missing_source", "The local Migurinth installation is incomplete. Restore its version JSON, client jar, asset index, and object store.");
    }
    std::string versionText;
    if (!launcher::readFile(source.versionJson, versionText)) return R::fail("missing_source", "Cannot read the local version description.");
    const json description = parseJson(versionText);
    if (description.is_discarded() || !description.is_object()) return R::fail("corrupt", "The local version description is not valid JSON.");

    bool invalidChecksum = false;
    std::optional<std::string> expectedClient;
    std::optional<std::string> expectedIndex;
    std::string indexUrl;
    if (description.contains("downloads") && description["downloads"].is_object() && description["downloads"].contains("client") &&
        description["downloads"]["client"].is_object()) {
        expectedClient = expectedChecksum(description["downloads"]["client"], "sha1", invalidChecksum);
    }
    if (description.contains("assetIndex") && description["assetIndex"].is_object()) {
        expectedIndex = expectedChecksum(description["assetIndex"], "sha1", invalidChecksum);
        indexUrl = stringOf(description["assetIndex"], "url");
    }
    if (invalidChecksum) return R::fail("corrupt", "The local version description contains an invalid SHA-1 checksum.");

    const std::string clientSha1 = launcher::sha1FileHex(source.jar);
    if (clientSha1.empty()) return R::fail("missing_source", "Cannot read the local Minecraft client jar.");
    if (expectedClient && *expectedClient != clientSha1) return R::fail("corrupt", "The local Minecraft client jar does not match its SHA-1 checksum.");
    report(progress, "verify", "Checking the local asset index", 1, 2);
    if (cancel.load()) return R::fail("cancelled", "Cancelled.");

    std::string indexText;
    if (!launcher::readFile(source.assetIndex, indexText)) return R::fail("missing_source", "Cannot read the local asset index.");
    std::string assetIndexSha1 = launcher::sha1Hex(indexText);
    const fs::path indexDestination = cache / "asset-index.json";
    if (expectedIndex && *expectedIndex != assetIndexSha1) {
        const json localIndex = parseJson(indexText);
        if (localIndex.is_discarded()) return R::fail("corrupt", "The local asset index is not valid JSON.");
        std::string cachedIndex;
        const json cached = launcher::readFile(indexDestination, cachedIndex) ? parseJson(cachedIndex) : json{};
        if (!cached.is_discarded() && launcher::sha1Hex(cachedIndex) == *expectedIndex && cached == localIndex) {
            indexText = std::move(cachedIndex);
            assetIndexSha1 = *expectedIndex;
        } else {
            if (!launcher::isSafeWebUrl(indexUrl)) return R::fail("network", "The verified official asset index is not cached and its download address is unavailable.");
            report(progress, "verify", "Verifying the official asset index", 0, 0);
            const launcher::HttpResponse official = http_.get(indexUrl);
            if (cancel.load()) return R::fail("cancelled", "Cancelled.");
            if (!official.ok()) {
                return R::fail(official.status == 0 ? "network" : "service",
                               official.status == 0 ? "Could not verify the local asset index: " + official.error
                                                    : "Mojang's official asset index is unavailable (status " + std::to_string(official.status) + ").");
            }
            if (launcher::sha1Hex(official.body) != *expectedIndex) return R::fail("corrupt", "The official asset index did not match its SHA-1 checksum.");
            const json officialIndex = parseJson(official.body);
            if (officialIndex.is_discarded() || officialIndex != localIndex) return R::fail("corrupt", "The local asset index differs from Mojang's verified index.");
            indexText = official.body;
            assetIndexSha1 = *expectedIndex;
            std::string why;
            if (!writeStaged(indexDestination, indexText, why)) return R::fail("disk", why);
        }
    }
    report(progress, "verify", "Local checksums are valid", 2, 2);
    if (cancel.load()) return R::fail("cancelled", "Cancelled.");

    const auto jar = falcon::ZipArchive::open(source.jar);
    if (!jar) return R::fail("corrupt", "The local Minecraft client jar could not be opened.");
    std::vector<std::string> entries;
    for (const std::string& name : jar->entryNames()) {
        if (name.empty() || name.back() == '/' || codeEntry(name)) continue;
        if ((name.rfind("assets/", 0) != 0 && name.rfind("data/", 0) != 0) || !safeWindowsRelativePath(name)) continue;
        entries.push_back(name);
    }
    std::error_code canonicalEc;
    const fs::path canonicalCache = fs::weakly_canonical(cache, canonicalEc);
    if (canonicalEc) return R::fail("disk", "Cannot resolve the cache folder " + pathText(cache) + ".");
    std::uint64_t extracted = 0;
    for (const std::string& name : entries) {
        if (cancel.load()) return R::fail("cancelled", "Cancelled.");
        report(progress, "extract", "Unpacking " + name, extracted, entries.size());
        const auto destination = safeDestination(canonicalCache, name);
        if (!destination) continue;
        const auto bytes = jar->read(name);
        if (!bytes) return R::fail("corrupt", "Could not unpack " + name + " from the local client jar.");
        if (!fileMatchesBytes(*destination, *bytes)) {
            const std::string contents(bytes->begin(), bytes->end());
            std::string why;
            if (!writeStaged(*destination, contents, why)) return R::fail("disk", why);
        }
        ++extracted;
    }
    report(progress, "extract", "Game assets and data are unpacked", extracted, entries.size());

    std::string cachedIndex;
    if (!launcher::readFile(indexDestination, cachedIndex) || cachedIndex != indexText) {
        std::string why;
        if (!writeStaged(indexDestination, indexText, why)) return R::fail("disk", why);
    }
    const auto parsedObjects = GameFiles::parseAssetIndex(indexText);
    if (!parsedObjects) return R::fail(parsedObjects.error);

    std::vector<launcher::AssetObject> objects;
    objects.reserve(parsedObjects->size());
    for (const launcher::AssetObject& object : *parsedObjects) {
        if (!validSha1(object.hash)) continue;
        if (!safeDestination(canonicalCache / "assets", object.key)) continue;
        objects.push_back(object);
    }
    const fs::path assetsRoot = canonicalCache / "assets";
    std::uint64_t completed = 0;
    for (const launcher::AssetObject& object : objects) {
        if (cancel.load()) return R::fail("cancelled", "Cancelled.");
        report(progress, "assets", "Materializing " + object.key, completed, objects.size());
        const fs::path destination = assetsRoot / fs::path(launcher::widen(object.key));
        if (launcher::sha1FileHex(destination) != object.hash) {
            const fs::path localObject = source.objects / fs::path(launcher::widen(object.hash.substr(0, 2))) / fs::path(launcher::widen(object.hash));
            if (!fs::is_regular_file(localObject, ec)) {
                return R::fail("missing_source", "The local asset object for " + object.key + " is missing. Restore the Migurinth object store.");
            }
            if (launcher::sha1FileHex(localObject) != object.hash) {
                return R::fail("corrupt", "The local asset object for " + object.key + " does not match its SHA-1 checksum.");
            }
            bool cancelled = false;
            std::string why;
            if (!copyVerified(localObject, destination, object.hash, cancel, cancelled, why)) {
                if (cancelled || cancel.load()) return R::fail("cancelled", "Cancelled.");
                return R::fail(why.find("checksum") != std::string::npos || why.find("changed") != std::string::npos ? "corrupt" : "disk", why);
            }
        }
        ++completed;
    }
    report(progress, "assets", "Local asset objects are ready", completed, objects.size());
    if (cancel.load()) return R::fail("cancelled", "Cancelled.");

    if (!assetsValid(cache / "assets")) {
        return R::fail("missing_assets", "The prepared assets are incomplete. Restore the eight title, texture, font, language, and splash files required by Falcon.");
    }
    if (!fs::is_directory(cache / "data" / "minecraft", ec)) {
        return R::fail("missing_data", "The local client jar did not provide data\\minecraft. Choose a complete Minecraft 26.3 installation.");
    }

    GameFiles files(http_, cacheRoot_, tables_);
    if (!files.hasTables(version)) {
        report(progress, "tables", "Preparing Falcon's data tables", 0, 0);
        const auto tables = files.installTables(version, [&](const launcher::InstallProgress& state) {
            report(progress, state.phase, state.label, state.done, state.total);
        }, cancel);
        if (!tables) return R::fail(tables.error);
    } else {
        report(progress, "tables", "Falcon's data tables are ready", 1, 1);
    }
    if (cancel.load()) return R::fail("cancelled", "Cancelled.");

    const json installed = {{"id", version}, {"clientSha1", clientSha1}, {"assetIndexSha1", assetIndexSha1}, {"assets", objects.size()}};
    std::string why;
    if (!writeStaged(cache / "installed.json", installed.dump(), why)) return R::fail("disk", why);
    report(progress, "done", "Game files are ready", 1, 1);
    return R::success(PreparedGame{cache, cache / "assets", cache, version, clientSha1, assetIndexSha1, objects.size()});
}

Result<PreparedGame> OfflineGame::useManual(const fs::path& folder) {
    using R = Result<PreparedGame>;
    const auto assets = normalizeAssetsRoot(folder);
    if (!assets || !assetsValid(*assets)) {
        return R::fail("invalid_assets", "Choose an assets folder containing minecraft with Falcon's required title, texture, font, language, and splash files.");
    }
    const fs::path gameRoot = assets->parent_path();
    if (!GameFiles::isGameDataDir(gameRoot)) {
        return R::fail("missing_data", "The selected assets are not a complete game folder. Choose a folder containing assets\\minecraft, data\\minecraft, and Falcon's exported data tables.");
    }
    PreparedGame prepared;
    prepared.cache = gameRoot;
    prepared.assets = gameRoot / "assets";
    prepared.data = gameRoot;
    const fs::path marker = gameRoot / "installed.json";
    std::error_code ec;
    if (fs::is_regular_file(marker, ec)) {
        std::string text;
        if (!launcher::readFile(marker, text)) return R::fail("missing_data", "Cannot read the complete game folder's installed.json.");
        const json installed = parseJson(text);
        if (installed.is_discarded() || !installed.is_object()) return R::fail("corrupt", "The complete game folder's installed.json is not valid JSON.");
        prepared.version = stringOf(installed, "id");
        prepared.clientSha1 = stringOf(installed, "clientSha1");
        prepared.assetIndexSha1 = stringOf(installed, "assetIndexSha1");
        prepared.assetObjects = numberOf(installed, "assets");
    }
    return R::success(std::move(prepared));
}

bool OfflineGame::isValidAssetsRoot(const fs::path& folder) {
    const auto assets = normalizeAssetsRoot(folder);
    return assets && assetsValid(*assets);
}

std::wstring OfflineGame::offlineUuid(const std::wstring& name) {
    const std::string prefix = "OfflinePlayer:";
    const std::string utf8 = launcher::narrow(name);
    std::vector<unsigned char> bytes(prefix.begin(), prefix.end());
    bytes.insert(bytes.end(), utf8.begin(), utf8.end());
    auto digest = md5(bytes);
    digest[6] = static_cast<unsigned char>((digest[6] & 0x0F) | 0x30);
    digest[8] = static_cast<unsigned char>((digest[8] & 0x3F) | 0x80);
    const std::string hex = launcher::toHex(digest.data(), digest.size());
    const std::wstring wide = launcher::widen(hex);
    return wide.substr(0, 8) + L"-" + wide.substr(8, 4) + L"-" + wide.substr(12, 4) + L"-" + wide.substr(16, 4) + L"-" + wide.substr(20);
}

std::wstring OfflineGame::quoteWindowsArg(const std::wstring& value) {
    bool quote = value.empty();
    for (const wchar_t c : value) {
        if (c == L' ' || c == L'\t' || c == L'"') quote = true;
    }
    if (!quote) return value;
    std::wstring out;
    out.reserve(value.size() * 2 + 2);
    out.push_back(L'"');
    std::size_t backslashes = 0;
    for (const wchar_t c : value) {
        if (c == L'\\') {
            ++backslashes;
            continue;
        }
        if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(backslashes, L'\\');
            out.push_back(c);
        }
        backslashes = 0;
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

}
