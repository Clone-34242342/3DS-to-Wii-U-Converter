#include "launcher_shader_store.h"

#ifdef RECOMP_MODULES
#include <coreinit/debug.h>
#include <coreinit/mcp.h>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <vector>
#include "../../third_party/3dsrecomp/runtime/s3.h"
#include "../../third_party/nlohmann/json.hpp"
#include "wiiu.h"

namespace wiiu {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
using File = std::unique_ptr<FILE, decltype(&fclose)>;
constexpr const char *namespace_id = "edc83de4-6e36-4d27-961a-7a42dcaab123";
const fs::path common = "fs:/vol/save/common";
const fs::path sd = "fs:/vol/external01/3ds-converter";
constexpr std::array<const char *, 3> names{"shaders.gsh", "shaders.idx", "fallback-shaders.bin"};
constexpr std::array<std::uint64_t, 3> limits{128ull << 20, 8ull << 20, (16ull << 20) + 16396};

std::string field(const Json &object, const char *name) {
    const auto it = object.find(name);
    const auto *text = it == object.end() ? nullptr : it->get_ptr<const std::string *>();
    return text ? *text : std::string{};
}

bool hex_string(const std::string &text, size_t size) {
    return text.size() == size && text.find_first_not_of("0123456789abcdef") == std::string::npos;
}

Json read_json(const fs::path &path) {
    File file(fopen(path.c_str(), "rb"), fclose);
    if (!file) return {};
    std::array<char, 8192> bytes{};
    const auto size = fread(bytes.data(), 1, bytes.size(), file.get());
    if (!size || fgetc(file.get()) != EOF || ferror(file.get())) return {};
    return Json::parse(bytes.data(), bytes.data() + size, nullptr, false);
}

// MCP describes the launcher that owns /vol/save/common. Cache the result for
// this process so repeated lookups never scan either device.
const std::string &native_storage_device() {
    static const std::string device = []() -> std::string {
        const int handle = MCP_Open();
        if (handle < 0) return {};
        MCPTitleListType title{};
        const int result = MCP_GetOwnTitleInfo(handle, &title);
        MCP_Close(handle);
        if (result < 0) return {};
        if (std::strncmp(title.indexedDevice, "mlc", 3) == 0 ||
            std::strncmp(title.indexedDevice, "nand", 4) == 0) return "nand";
        if (std::strncmp(title.indexedDevice, "usb", 3) == 0) return "usb";
        return {};
    }();
    return device;
}

fs::path storage_root(const std::string &device) {
    if (device == "sd") return sd / "shared-shaders";
    const auto &native = native_storage_device();
    // An unspecified preference follows the launcher save: internal storage
    // first, or USB when the launcher was installed there.
    if (native.empty() || (!device.empty() && native != device)) return {};
    return common / "shared-shaders";
}

std::string program_id(const Json &inputs) {
    auto id = field(inputs, "program_id");
    for (char &digit : id) {
        if (digit >= 'A' && digit <= 'F') digit += 'a' - 'A';
    }
    return id;
}

std::string digest(const fs::path &path, std::uint64_t size, FILE *out = nullptr) {
    File input(fopen(path.c_str(), "rb"), fclose);
    if (!input) return {};
    s3::Sha256 sha;
    std::vector<unsigned char> buffer(64 << 10);
    while (size) {
        const auto chunk = static_cast<size_t>(std::min<std::uint64_t>(size, buffer.size()));
        if (fread(buffer.data(), 1, chunk, input.get()) != chunk ||
            (out && fwrite(buffer.data(), 1, chunk, out) != chunk)) return {};
        sha.add(buffer.data(), chunk);
        size -= chunk;
    }
    return fgetc(input.get()) == EOF && !ferror(input.get()) ? sha.finish() : std::string{};
}

bool matches_program(const Json &manifest, const std::string &title) {
    const auto hashes = manifest.find("program_sha256");
    if (hashes == manifest.end() || !hashes->is_object() || hashes->size() != 2) return false;
    const auto content = common / "converter-games" / title / "content";
    for (const char *name : {"code.bin", "exheader.bin"}) {
        std::error_code error;
        const auto path = content / name;
        const auto size = fs::file_size(path, error);
        const auto expected = field(*hashes, name);
        if (error || !size || size > (128ull << 20) || !hex_string(expected, 64) ||
            digest(path, size) != expected) return false;
    }
    return true;
}

bool valid_manifest(const Json &manifest, const std::string &title) {
    const auto inputs = manifest.find("inputs");
    return manifest.contains("format") && manifest["format"] == 1 &&
           field(manifest, "kind") == "shaders" &&
           field(manifest, "library_namespace") == namespace_id &&
           field(manifest, "shader_contract") == CONVERTER_SHADER_CONTRACT &&
           inputs != manifest.end() && program_id(*inputs) == title;
}

bool publish_blob(const fs::path &source, const fs::path &dest, const std::string &hash, std::uint64_t size) {
    if (digest(dest, size) == hash) return true;
    if (!ensure_save_capacity(dest.string(), size)) return false;
    const auto temporary = dest.string() + ".new";
    FILE *output = fopen(temporary.c_str(), "wb");
    if (!output) return false;
    const bool copied = digest(source, size, output) == hash;
    const bool closed = fclose(output) == 0;
    const bool published = copied && closed && rename(temporary.c_str(), dest.c_str()) == 0;
    if (!published) remove(temporary.c_str());
    return published;
}

std::array<std::string, 3> resolve(const Json &manifest, const std::string &title, const fs::path *incoming = nullptr) {
    if (!valid_manifest(manifest, title)) return {};
    const auto store = storage_root(field(manifest, "storage"));
    const auto files = manifest.find("files");
    if (store.empty() || files == manifest.end() || !files->is_object() || files->size() != names.size()) return {};
    std::error_code error;
    if (incoming) fs::create_directories(store / "blobs", error);
    if (error) return {};
    std::array<std::string, 3> paths;
    for (size_t i = 0; i < names.size(); ++i) {
        const auto item = files->find(names[i]);
        if (item == files->end() || !item->is_object()) return {};
        const auto length = item->find("size");
        const auto hash = field(*item, "sha256");
        if (length == item->end() || !length->is_number_unsigned() || !hex_string(hash, 64)) return {};
        const auto size = length->get<std::uint64_t>();
        if (!size || size > limits[i]) return {};
        const auto blob = store / "blobs" / hash;
        if (incoming) {
            const auto source = *incoming / names[i];
            if (!publish_blob(source, blob, hash, size)) return {};
        } else if (fs::file_size(blob, error) != size || error) {
            return {};
        }
        paths[i] = blob.string();
    }
    return paths;
}

fs::path selection(const std::string &title) {
    return common / "shader-generations" / (title + ".json");
}

bool publish_selection(const fs::path &path, const Json &state) {
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    if (error) return false;
    const auto temp = path.string() + ".new";
    const auto bytes = state.dump();
    FILE *file = fopen(temp.c_str(), "wb");
    if (!file) return false;
    const bool written = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    const bool closed = fclose(file) == 0;
    const bool published = written && closed && rename(temp.c_str(), path.c_str()) == 0;
    if (!published) remove(temp.c_str());
    return published;
}

bool import_package(const fs::path &path) {
    auto manifest = read_json(path / "manifest.json");
    if (!manifest.is_object()) return false;
    const auto inputs = manifest.find("inputs");
    const auto title = inputs == manifest.end() ? std::string{} : program_id(*inputs);
    if (!hex_string(title, 16) || !valid_manifest(manifest, title) || !matches_program(manifest, title)) return false;
    const auto target = selection(title);
    const auto state = read_json(target);
    const auto current = state.find("current");
    if (current != state.end() && *current == manifest && !resolve(manifest, title).front().empty()) return true;
    if (resolve(manifest, title, &path).front().empty()) return false;
    save_flush(true);
    Json previous;
    if (current != state.end() && !resolve(*current, title).front().empty()) {
        previous = *current;
    } else if (const auto prior = state.find("previous"); prior != state.end()) {
        previous = *prior;
    }
    if (!publish_selection(target, {{"current", manifest}, {"previous", previous}})) return false;
    save_flush(true);
    return true;
}
}  // namespace

void import_launcher_shaders() {
    std::error_code error;
    const auto inbox = sd / "inbox";
    std::vector<fs::path> packages;
    for (fs::directory_iterator it(inbox, error), end; !error && it != end; it.increment(error)) {
        if (it->path().filename().string().starts_with("shaders-") && it->is_directory(error))
            packages.push_back(it->path());
        error.clear();
    }
    std::sort(packages.begin(), packages.end());
    for (const auto &path : packages) {
        const bool imported = import_package(path);
        OSReport("[converter] shader import %s: %s\n", imported ? "accepted" : "rejected", path.filename().c_str());
        if (imported) {
            fs::rename(path, inbox / (".imported-" + path.filename().string()), error);
            if (error) break;
        }
    }
}

std::array<std::string, 3> launcher_shader_files(std::uint64_t program_id) {
    char title[17];
    snprintf(title, sizeof title, "%016llx", static_cast<unsigned long long>(program_id));
    const auto state = read_json(selection(title));
    for (const char *slot : {"current", "previous"}) {
        const auto manifest = state.find(slot);
        if (manifest == state.end() || !matches_program(*manifest, title)) continue;
        const auto paths = resolve(*manifest, title);
        if (!paths.front().empty()) {
            OSReport("[converter] loading %s shared shaders for %s from %s\n", slot, title, field(*manifest, "storage").c_str());
            return paths;
        }
    }
    return {};
}
}
#endif
