#pragma once

#include "phoenix/assets/Asset.hpp"
#include "phoenix/core/JobSystem.hpp"

#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace phx {

// Imports a 3D model (glTF, GLB, OBJ, FBX, ... through Assimp) into the
// engine's mesh/material representation. Returns nullptr on failure and
// fills `error` when provided.
std::shared_ptr<ModelAsset> importModel(const std::string& path, std::string* error = nullptr);

// Imports an image (PNG/JPG/TGA/PPM/...) as RGBA8 via stb_image.
std::shared_ptr<TextureAsset> importTexture(const std::string& path,
                                           std::string* error = nullptr);

// Path-keyed, thread-safe asset cache. Entries are kept alive only while
// someone holds a shared_ptr, so unused assets unload automatically.
class AssetRegistry {
public:
    std::shared_ptr<const ModelAsset> loadModel(const std::string& path,
                                               std::string* error = nullptr);
    std::shared_ptr<const TextureAsset> loadTexture(const std::string& path,
                                                   std::string* error = nullptr);

    // Loads on the job system; the cache is updated when the future is
    // consumed. Safe to call from the main thread.
    std::future<std::shared_ptr<const ModelAsset>> loadModelAsync(JobSystem& jobs,
                                                                 const std::string& path);
    std::future<std::shared_ptr<const TextureAsset>> loadTextureAsync(JobSystem& jobs,
                                                                     const std::string& path);

    void clear();

private:
    std::mutex m_mutex;
    std::unordered_map<std::string, std::weak_ptr<const ModelAsset>> m_models;
    std::unordered_map<std::string, std::weak_ptr<const TextureAsset>> m_textures;
};

} // namespace phx
