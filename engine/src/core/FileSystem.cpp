#include "phoenix/core/FileSystem.hpp"

#include "phoenix/core/Log.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace fsys = std::filesystem;

namespace phx::fs {
namespace {

std::string& assetRootStorage() {
    static std::string root = "assets";
    return root;
}

fsys::path toPath(std::string_view p) {
    return fsys::path(std::string(p));
}

std::string toUtf8(const fsys::path& p) {
    return p.generic_string();
}

} // namespace

bool exists(const std::string& path) {
    std::error_code ec;
    return fsys::exists(toPath(path), ec);
}

bool isDirectory(const std::string& path) {
    std::error_code ec;
    return fsys::is_directory(toPath(path), ec);
}

std::optional<std::string> readText(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        PHX_WARN("FileSystem", "cannot open '" << path << "' for reading");
        return std::nullopt;
    }
    std::string data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return data;
}

std::optional<std::vector<u8>> readBinary(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        PHX_WARN("FileSystem", "cannot open '" << path << "' for reading");
        return std::nullopt;
    }
    const std::streamsize size = in.tellg();
    in.seekg(0, std::ios::beg);
    std::vector<u8> data(static_cast<usize>(size));
    if (size > 0 && !in.read(reinterpret_cast<char*>(data.data()), size)) {
        PHX_WARN("FileSystem", "failed reading '" << path << "'");
        return std::nullopt;
    }
    return data;
}

bool writeText(const std::string& path, std::string_view text) {
    const fsys::path p = toPath(path);
    if (p.has_parent_path()) {
        std::error_code ec;
        fsys::create_directories(p.parent_path(), ec);
    }
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) {
        PHX_WARN("FileSystem", "cannot open '" << path << "' for writing");
        return false;
    }
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    return static_cast<bool>(out);
}

bool writeBinary(const std::string& path, const void* data, usize size) {
    const fsys::path p = toPath(path);
    if (p.has_parent_path()) {
        std::error_code ec;
        fsys::create_directories(p.parent_path(), ec);
    }
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) {
        PHX_WARN("FileSystem", "cannot open '" << path << "' for writing");
        return false;
    }
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    return static_cast<bool>(out);
}

std::string join(std::string_view a, std::string_view b) {
    if (a.empty()) return std::string(b);
    if (b.empty()) return std::string(a);
    std::string result(a);
    if (result.back() != '/') result.push_back('/');
    usize skip = 0;
    while (skip < b.size() && b[skip] == '/') ++skip;
    result.append(b.substr(skip));
    return result;
}

std::string parent(std::string_view path) {
    const auto pos = path.find_last_of('/');
    if (pos == std::string_view::npos) return ".";
    if (pos == 0) return "/";
    return std::string(path.substr(0, pos));
}

std::string filename(std::string_view path) {
    const auto pos = path.find_last_of('/');
    return std::string(pos == std::string_view::npos ? path : path.substr(pos + 1));
}

std::string stem(std::string_view path) {
    std::string name = filename(path);
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return name;
    return name.substr(0, dot);
}

std::string extension(std::string_view path) {
    const std::string name = filename(path);
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos) return {};
    std::string ext = name.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

std::string normalize(std::string_view path) {
    std::error_code ec;
    const fsys::path p = fsys::weakly_canonical(toPath(path), ec);
    return ec ? std::string(path) : toUtf8(p);
}

std::vector<std::string> listDirectory(const std::string& path) {
    std::vector<std::string> entries;
    std::error_code ec;
    for (const auto& entry : fsys::directory_iterator(toPath(path), ec)) {
        entries.push_back(toUtf8(entry.path()));
    }
    std::sort(entries.begin(), entries.end());
    return entries;
}

bool createDirectories(const std::string& path) {
    std::error_code ec;
    fsys::create_directories(toPath(path), ec);
    return !ec;
}

std::string assetPath(std::string_view relative) {
    return join(assetRootStorage(), relative);
}

void setAssetRoot(std::string root) {
    assetRootStorage() = std::move(root);
}

const std::string& assetRoot() {
    return assetRootStorage();
}

} // namespace phx::fs
