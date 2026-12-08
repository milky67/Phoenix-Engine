#pragma once

#include "phoenix/core/Json.hpp"
#include "phoenix/ecs/ECS.hpp"
#include "phoenix/math/Math.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace phx {

struct NameComponent {
    std::string name;
};

struct TransformComponent {
    Transform local;
    Mat4 world = Mat4::identity();
};

struct HierarchyComponent {
    Entity parent{};
    std::vector<Entity> children;
};

struct VisibilityComponent {
    bool visible = true;
};

// Scene = ECS world + transform hierarchy + (de)serialization.
//
// Components registered through registerComponentSerializer() are saved
// under "components" in the JSON scene file, which is how renderer, physics,
// scripting and editor components persist without Scene knowing about them.
class Scene {
public:
    Scene() = default;

    Entity createEntity(std::string_view name = "Entity");
    void destroyEntity(Entity entity);
    void setParent(Entity child, Entity parent);
    void clear();

    [[nodiscard]] std::vector<Entity> roots() const;
    [[nodiscard]] std::vector<Entity> entities() const { return m_entities; }
    [[nodiscard]] Entity findByName(std::string_view name) const;

    // Recomputes world matrices for the whole hierarchy.
    void updateTransforms();

    [[nodiscard]] Json toJson() const;
    bool fromJson(const Json& json);
    [[nodiscard]] std::string serialize() const { return toJson().dump(); }
    bool deserialize(std::string_view text);

    [[nodiscard]] World& world() { return m_world; }
    [[nodiscard]] const World& world() const { return m_world; }

    struct ComponentSerializer {
        std::string name;
        std::function<Json(const World&, Entity)> save;
        std::function<void(World&, Entity, const Json&)> load;
    };
    void registerComponentSerializer(ComponentSerializer serializer);
    [[nodiscard]] const std::vector<ComponentSerializer>& componentSerializers() const {
        return m_serializers;
    }

private:
    void updateTransformsRecursive(Entity entity, const Mat4& parentWorld);
    void collectDescendants(Entity entity, std::vector<Entity>& out) const;
    bool isAncestorOf(Entity ancestor, Entity entity) const;

    World m_world;
    std::vector<Entity> m_entities;
    std::vector<ComponentSerializer> m_serializers;
};

} // namespace phx
