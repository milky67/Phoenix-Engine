#include "phoenix/assets/AssetLoader.hpp"

#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"

#ifdef PHX_HAS_ASSIMP
#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#endif

#ifdef PHX_HAS_STB
#include <stb_image.h>
#endif

#include <algorithm>
#include <cstring>

namespace phx {
namespace {

#ifdef PHX_HAS_ASSIMP

Mat4 fromAiMatrix(const aiMatrix4x4& m) {
    // Assimp matrices are row-major; Mat4 is column-major.
    Mat4 out = Mat4::identity();
    for (usize row = 0; row < 4; ++row)
        for (usize col = 0; col < 4; ++col) out.at(row, col) = m[static_cast<unsigned>(row)][static_cast<unsigned>(col)];
    return out;
}

std::string texturePath(const aiMaterial* material, aiTextureType type) {
    aiString path;
    if (material->GetTexture(type, 0, &path) == AI_SUCCESS) return std::string(path.C_Str());
    return {};
}

Material convertMaterial(const aiMaterial* material, u32 index) {
    Material out;
    aiString name;
    if (material->Get(AI_MATKEY_NAME, name) == AI_SUCCESS && name.length > 0)
        out.name = name.C_Str();
    else
        out.name = "Material_" + std::to_string(index);

    aiColor4D baseColor(1.0f, 1.0f, 1.0f, 1.0f);
    bool hasBaseColor = false;
    if (material->Get(AI_MATKEY_BASE_COLOR, baseColor) == AI_SUCCESS) {
        hasBaseColor = true;
    } else if (material->Get(AI_MATKEY_COLOR_DIFFUSE, baseColor) == AI_SUCCESS) {
        hasBaseColor = true;
    }
    if (hasBaseColor) out.baseColor = {baseColor.r, baseColor.g, baseColor.b, baseColor.a};

    f32 value = 0.0f;
    if (material->Get(AI_MATKEY_METALLIC_FACTOR, value) == AI_SUCCESS) out.metallic = value;
    if (material->Get(AI_MATKEY_ROUGHNESS_FACTOR, value) == AI_SUCCESS) out.roughness = value;
    if (material->Get(AI_MATKEY_OPACITY, value) == AI_SUCCESS) out.opacity = value;

    aiColor3D emissive(0.0f, 0.0f, 0.0f);
    if (material->Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == AI_SUCCESS)
        out.emissive = {emissive.r, emissive.g, emissive.b};

    out.baseColorTexture = texturePath(material, aiTextureType_BASE_COLOR);
    if (out.baseColorTexture.empty())
        out.baseColorTexture = texturePath(material, aiTextureType_DIFFUSE);
    out.normalTexture = texturePath(material, aiTextureType_NORMALS);
    out.metallicRoughnessTexture = texturePath(material, aiTextureType_METALNESS);
    if (out.metallicRoughnessTexture.empty()) {
        // glTF packs occlusion/roughness/metallic; assimp exposes roughness separately.
        out.metallicRoughnessTexture =
            texturePath(material, aiTextureType_DIFFUSE_ROUGHNESS);
    }
    out.emissiveTexture = texturePath(material, aiTextureType_EMISSIVE);
    return out;
}

void processNode(const aiScene* scene, const aiNode* node, const Mat4& parentTransform,
                 ModelAsset& model) {
    const Mat4 transform = parentTransform * fromAiMatrix(node->mTransformation);
    const Mat4 normalMatrix = transform.normalMatrix();

    for (unsigned i = 0; i < node->mNumMeshes; ++i) {
        const aiMesh* aiMesh = scene->mMeshes[node->mMeshes[i]];
        if (!aiMesh || aiMesh->mNumVertices == 0) continue;

        MeshAsset mesh;
        mesh.name = aiMesh->mName.length > 0 ? aiMesh->mName.C_Str() : "Mesh";
        mesh.materialIndex = aiMesh->mMaterialIndex < scene->mNumMaterials
                                 ? static_cast<i32>(aiMesh->mMaterialIndex)
                                 : -1;
        const bool hasNormals = aiMesh->HasNormals();
        const bool hasUv = aiMesh->HasTextureCoords(0);
        const bool hasTangents = aiMesh->HasTangentsAndBitangents();

        mesh.vertices.reserve(aiMesh->mNumVertices);
        for (unsigned v = 0; v < aiMesh->mNumVertices; ++v) {
            Vertex vertex;
            const aiVector3D& position = aiMesh->mVertices[v];
            vertex.position = transform.transformPoint({position.x, position.y, position.z});

            aiVector3D normal = hasNormals ? aiMesh->mNormals[v] : aiVector3D(0, 1, 0);
            vertex.normal =
                normalMatrix.transformDirection({normal.x, normal.y, normal.z}).normalized();
            if (vertex.normal.lengthSquared() < kEpsilon) vertex.normal = {0, 1, 0};

            if (hasUv) {
                vertex.uv = {aiMesh->mTextureCoords[0][v].x, aiMesh->mTextureCoords[0][v].y};
            }
            if (hasTangents) {
                const aiVector3D& tangent = aiMesh->mTangents[v];
                vertex.tangent = {tangent.x, tangent.y, tangent.z, 1.0f};
            } else {
                // Derive an arbitrary tangent orthogonal to the normal.
                const Vec3 up = std::abs(vertex.normal.y) > 0.9f ? kAxisX : kAxisY;
                const Vec3 tangent = vertex.normal.cross(up).normalized();
                vertex.tangent = {tangent.x, tangent.y, tangent.z, 1.0f};
            }
            mesh.bounds.expand(vertex.position);
            mesh.vertices.push_back(vertex);
        }

        mesh.indices.reserve(aiMesh->mNumFaces * 3);
        for (unsigned f = 0; f < aiMesh->mNumFaces; ++f) {
            const aiFace& face = aiMesh->mFaces[f];
            if (face.mNumIndices < 3) continue;
            // Triangles only (aiProcess_Triangulate).
            for (unsigned k = 0; k < 3; ++k) mesh.indices.push_back(face.mIndices[k]);
        }
        if (!mesh.indices.empty()) model.meshes.push_back(std::move(mesh));
    }

    for (unsigned i = 0; i < node->mNumChildren; ++i) {
        processNode(scene, node->mChildren[i], transform, model);
    }
}

#endif // PHX_HAS_ASSIMP

void setError(std::string* error, const char* message) {
    if (error) *error = message;
}

} // namespace

std::shared_ptr<ModelAsset> importModel(const std::string& path, std::string* error) {
#ifndef PHX_HAS_ASSIMP
    (void)path;
    setError(error, "Assimp support was not compiled in");
    return nullptr;
#else
    if (!fs::exists(path)) {
        setError(error, "file not found");
        return nullptr;
    }
    Assimp::Importer importer;
    const aiScene* scene =
        importer.ReadFile(path, aiProcess_Triangulate | aiProcess_GenSmoothNormals |
                                    aiProcess_CalcTangentSpace | aiProcess_JoinIdenticalVertices |
                                    aiProcess_ImproveCacheLocality | aiProcess_SortByPType);
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        setError(error, importer.GetErrorString());
        return nullptr;
    }

    auto model = std::make_shared<ModelAsset>();
    model->name = fs::stem(path);
    model->sourcePath = path;

    model->materials.reserve(scene->mNumMaterials);
    for (unsigned i = 0; i < scene->mNumMaterials; ++i) {
        model->materials.push_back(convertMaterial(scene->mMaterials[i], i));
    }

    processNode(scene, scene->mRootNode, Mat4::identity(), *model);
    if (model->meshes.empty()) {
        setError(error, "model contains no triangle meshes");
        return nullptr;
    }
    return model;
#endif
}

std::shared_ptr<TextureAsset> importTexture(const std::string& path, std::string* error) {
#ifndef PHX_HAS_STB
    (void)path;
    setError(error, "stb_image support was not compiled in");
    return nullptr;
#else
    int width = 0, height = 0, channels = 0;
    stbi_uc* data = stbi_load(path.c_str(), &width, &height, &channels, STBI_rgb_alpha);
    if (!data) {
        setError(error, stbi_failure_reason());
        return nullptr;
    }
    auto texture = std::make_shared<TextureAsset>();
    texture->name = fs::stem(path);
    texture->sourcePath = path;
    texture->width = static_cast<u32>(width);
    texture->height = static_cast<u32>(height);
    texture->channels = 4;
    const usize size = static_cast<usize>(width) * static_cast<usize>(height) * 4u;
    texture->pixels.resize(size);
    std::memcpy(texture->pixels.data(), data, size);
    stbi_image_free(data);
    return texture;
#endif
}

// ---------------------------------------------------------------------------
// AssetRegistry
// ---------------------------------------------------------------------------
std::shared_ptr<const ModelAsset> AssetRegistry::loadModel(const std::string& path,
                                                           std::string* error) {
    {
        std::lock_guard lock(m_mutex);
        const auto it = m_models.find(path);
        if (it != m_models.end()) {
            if (auto cached = it->second.lock()) return cached;
        }
    }
    std::string localError;
    auto model = importModel(path, error ? error : &localError);
    if (!model) {
        if (error && error->empty()) *error = localError;
        return nullptr;
    }
    std::shared_ptr<const ModelAsset> shared = std::move(model);
    {
        std::lock_guard lock(m_mutex);
        m_models[path] = shared;
    }
    return shared;
}

std::shared_ptr<const TextureAsset> AssetRegistry::loadTexture(const std::string& path,
                                                               std::string* error) {
    {
        std::lock_guard lock(m_mutex);
        const auto it = m_textures.find(path);
        if (it != m_textures.end()) {
            if (auto cached = it->second.lock()) return cached;
        }
    }
    std::string localError;
    auto texture = importTexture(path, error ? error : &localError);
    if (!texture) {
        if (error && error->empty()) *error = localError;
        return nullptr;
    }
    std::shared_ptr<const TextureAsset> shared = std::move(texture);
    {
        std::lock_guard lock(m_mutex);
        m_textures[path] = shared;
    }
    return shared;
}

std::future<std::shared_ptr<const ModelAsset>> AssetRegistry::loadModelAsync(
    JobSystem& jobs, const std::string& path) {
    return jobs.submit([this, path]() { return loadModel(path); });
}

std::future<std::shared_ptr<const TextureAsset>> AssetRegistry::loadTextureAsync(
    JobSystem& jobs, const std::string& path) {
    return jobs.submit([this, path]() { return loadTexture(path); });
}

void AssetRegistry::clear() {
    std::lock_guard lock(m_mutex);
    m_models.clear();
    m_textures.clear();
}

} // namespace phx
