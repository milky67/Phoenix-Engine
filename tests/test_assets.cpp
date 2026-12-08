#include "TestHarness.hpp"

#include "phoenix/assets/AssetLoader.hpp"
#include "phoenix/core/FileSystem.hpp"

using namespace phx;

namespace {

std::string tempPath(const char* name) {
    return fs::join(fs::join(".", "test_output"), name);
}

} // namespace

TEST_CASE("assets/import gltf triangle") {
    const std::string path = std::string(PHX_TEST_ASSET_DIR) + "/triangle.gltf";
    std::string error;
    auto model = importModel(path, &error);
    CHECK_MSG(model != nullptr, error);
    if (!model) return;
    CHECK_EQ(model->meshes.size(), usize{1});
    CHECK(model->totalTriangles() >= 1);
    CHECK(model->meshes[0].bounds.valid());
    CHECK(!model->materials.empty());
    if (!model->materials.empty()) {
        CHECK_NEAR(model->materials[0].baseColor.x, 0.9f, 0.05f);
        CHECK_NEAR(model->materials[0].roughness, 0.5f, 0.05f);
    }
}

TEST_CASE("assets/import obj") {
    const std::string obj = R"(# quad
v 0 0 0
v 1 0 0
v 1 1 0
v 0 1 0
vn 0 0 1
vt 0 0
vt 1 0
vt 1 1
vt 0 1
f 1/1/1 2/2/1 3/3/1
f 1/1/1 3/3/1 4/4/1
)";
    const std::string path = tempPath("quad.obj");
    CHECK(fs::writeText(path, obj));
    std::string error;
    auto model = importModel(path, &error);
    CHECK_MSG(model != nullptr, error);
    if (!model) return;
    CHECK_EQ(model->totalTriangles(), usize{2});
    CHECK_NEAR(model->meshes[0].bounds.max.x, 1.0f, 1e-5f);
    CHECK_NEAR(model->meshes[0].bounds.max.y, 1.0f, 1e-5f);
}

TEST_CASE("assets/import missing file fails cleanly") {
    std::string error;
    auto model = importModel("does_not_exist.gltf", &error);
    CHECK(model == nullptr);
    CHECK(!error.empty());
}

TEST_CASE("assets/import texture ppm") {
    // 2x2 P6 PPM: red, green / blue, white
    std::string ppm = "P6\n2 2\n255\n";
    const unsigned char pixels[] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255};
    ppm.append(reinterpret_cast<const char*>(pixels), sizeof(pixels));
    const std::string path = tempPath("colors.ppm");
    CHECK(fs::writeBinary(path, ppm.data(), ppm.size()));

    std::string error;
    auto texture = importTexture(path, &error);
    CHECK_MSG(texture != nullptr, error);
    if (!texture) return;
    CHECK_EQ(texture->width, u32{2});
    CHECK_EQ(texture->height, u32{2});
    CHECK_EQ(texture->pixels.size(), usize{16});
    CHECK_EQ(texture->pixels[0], u8{255}); // red channel of first pixel
    CHECK_EQ(texture->pixels[1], u8{0});
}

TEST_CASE("assets/cache returns the same instance") {
    const std::string path = std::string(PHX_TEST_ASSET_DIR) + "/triangle.gltf";
    AssetRegistry registry;
    std::string error;
    auto first = registry.loadModel(path, &error);
    CHECK_MSG(first != nullptr, error);
    auto second = registry.loadModel(path, &error);
    CHECK(first.get() == second.get());

    registry.clear();
    auto third = registry.loadModel(path, &error);
    CHECK_MSG(third != nullptr, error);
}

TEST_CASE("assets/async loading through the job system") {
    const std::string path = std::string(PHX_TEST_ASSET_DIR) + "/triangle.gltf";
    AssetRegistry registry;
    JobSystem jobs(2);
    auto future = registry.loadModelAsync(jobs, path);
    auto model = future.get();
    CHECK(model != nullptr);
    CHECK_EQ(jobs.threadCount(), u32{2});
}
