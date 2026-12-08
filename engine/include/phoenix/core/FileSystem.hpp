#pragma once

#include "phoenix/core/Types.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace phx {

// Thin platform-neutral file utilities. Paths are UTF-8 strings and use '/'
// as separator on every platform (Windows accepts it as well).
namespace fs {

[[nodiscard]] bool exists(const std::string& path);
[[nodiscard]] bool isDirectory(const std::string& path);

[[nodiscard]] std::optional<std::string> readText(const std::string& path);
[[nodiscard]] std::optional<std::vector<u8>> readBinary(const std::string& path);

[[nodiscard]] bool writeText(const std::string& path, std::string_view text);
[[nodiscard]] bool writeBinary(const std::string& path, const void* data, usize size);

[[nodiscard]] std::string join(std::string_view a, std::string_view b);
[[nodiscard]] std::string parent(std::string_view path);
[[nodiscard]] std::string filename(std::string_view path);
[[nodiscard]] std::string stem(std::string_view path);
[[nodiscard]] std::string extension(std::string_view path); // with dot, lowercase
[[nodiscard]] std::string normalize(std::string_view path);

[[nodiscard]] std::vector<std::string> listDirectory(const std::string& path);
[[nodiscard]] bool createDirectories(const std::string& path);

// Resolves `relative` against the asset root configured with setAssetRoot().
[[nodiscard]] std::string assetPath(std::string_view relative);
void setAssetRoot(std::string root);
[[nodiscard]] const std::string& assetRoot();

} // namespace fs
} // namespace phx
