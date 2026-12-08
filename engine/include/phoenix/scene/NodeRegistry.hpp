#pragma once

#include "phoenix/core/Json.hpp"
#include "phoenix/scene/Scene.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace phx {

// Registration record for an ECS component type: display name, runtime type
// id and optional JSON (de)serialization used by scene files and the editor.
struct ComponentRegistration {
    std::string name;
    TypeId type = 0;
    bool editorVisible = true;
    bool serializable = true;
    std::function<Json(const World&, Entity)> save;
    std::function<void(World&, Entity, const Json&)> load;

    [[nodiscard]] bool hasSerializer() const { return save && load; }
};

// A creatable node type (like Unity GameObjects presets / Godot nodes).
struct NodeTypeRegistration {
    std::string name;
    std::string category; // Core, 3D, Physics, Lighting, Scripting...
    std::string description;
    std::function<Entity(Scene&)> create;
};

// Central registry of component types and node types. The editor builds its
// "Add Node" menu and inspector from this, and scene serialization uses the
// component serializers registered here.
class NodeRegistry {
public:
    static NodeRegistry& instance();

    // --- component types ---------------------------------------------------
    template <class T>
    ComponentRegistration& registerComponent(std::string name, bool editorVisible = true) {
        ComponentRegistration registration;
        registration.name = std::move(name);
        registration.type = typeId<T>();
        registration.editorVisible = editorVisible;
        return addComponent(std::move(registration));
    }

    void setComponentSerializer(std::string_view name,
                                std::function<Json(const World&, Entity)> save,
                                std::function<void(World&, Entity, const Json&)> load);
    void setEditorVisible(std::string_view name, bool visible);

    [[nodiscard]] const ComponentRegistration* findComponent(TypeId type) const;
    [[nodiscard]] const ComponentRegistration* findComponent(std::string_view name) const;
    [[nodiscard]] const std::vector<ComponentRegistration>& components() const {
        return m_components;
    }

    // --- node types ----------------------------------------------------------
    void registerNodeType(NodeTypeRegistration registration);
    [[nodiscard]] const NodeTypeRegistration* findNodeType(std::string_view name) const;
    [[nodiscard]] const std::vector<NodeTypeRegistration>& nodeTypes() const {
        return m_nodeTypes;
    }
    [[nodiscard]] std::vector<std::string> nodeCategories() const;

    // Instantiates a node into the scene; returns an invalid entity when the
    // type is unknown.
    Entity createNode(Scene& scene, std::string_view typeName) const;

    // Registers every built-in component and node type exactly once.
    void registerBuiltins();
    [[nodiscard]] bool builtinsRegistered() const { return m_builtinsRegistered; }

    void clear();

private:
    ComponentRegistration& addComponent(ComponentRegistration registration);

    std::vector<ComponentRegistration> m_components;
    std::vector<NodeTypeRegistration> m_nodeTypes;
    bool m_builtinsRegistered = false;
};

// Adds every registered component serializer to the scene so scene files
// round-trip the component library.
void applyRegistrySerializers(const NodeRegistry& registry, Scene& scene);

} // namespace phx
