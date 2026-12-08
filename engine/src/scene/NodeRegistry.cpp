#include "phoenix/scene/NodeRegistry.hpp"

#include "phoenix/core/Log.hpp"
#include "phoenix/physics/Physics.hpp"
#include "phoenix/scene/Components.hpp"

#include <algorithm>

namespace phx {
namespace {

Json vec3ToJson(const Vec3& v) { return Json::Array{v.x, v.y, v.z}; }
Vec3 vec3FromJson(const Json& j) {
    return {j.at(0).asFloat(), j.at(1).asFloat(), j.at(2).asFloat()};
}
Json vec4ToJson(const Vec4& v) { return Json::Array{v.x, v.y, v.z, v.w}; }
Vec4 vec4FromJson(const Json& j) {
    return {j.at(0).asFloat(), j.at(1).asFloat(), j.at(2).asFloat(), j.at(3).asFloat()};
}

template <class T, class Save, class Load>
void registerWithSerializer(NodeRegistry& registry, const char* name, Save save, Load load,
                            bool editorVisible = true) {
    registry.registerComponent<T>(name, editorVisible);
    registry.setComponentSerializer(
        name, [save](const World& world, Entity entity) -> Json {
            const auto* component = world.get<T>(entity);
            if (!component) return Json();
            return save(*component);
        },
        [load](World& world, Entity entity, const Json& json) {
            world.add<T>(entity, load(json));
        });
}

} // namespace

NodeRegistry& NodeRegistry::instance() {
    static NodeRegistry registry;
    return registry;
}

ComponentRegistration& NodeRegistry::addComponent(ComponentRegistration registration) {
    for (auto& existing : m_components) {
        if (existing.type == registration.type) return existing;
    }
    m_components.push_back(std::move(registration));
    return m_components.back();
}

void NodeRegistry::setComponentSerializer(
    std::string_view name, std::function<Json(const World&, Entity)> save,
    std::function<void(World&, Entity, const Json&)> load) {
    for (auto& component : m_components) {
        if (component.name == name) {
            component.save = std::move(save);
            component.load = std::move(load);
            component.serializable = true;
            return;
        }
    }
    PHX_WARN("NodeRegistry", "serializer registered for unknown component '" << name << "'");
}

void NodeRegistry::setEditorVisible(std::string_view name, bool visible) {
    for (auto& component : m_components) {
        if (component.name == name) {
            component.editorVisible = visible;
            return;
        }
    }
}

const ComponentRegistration* NodeRegistry::findComponent(TypeId type) const {
    for (const auto& component : m_components) {
        if (component.type == type) return &component;
    }
    return nullptr;
}

const ComponentRegistration* NodeRegistry::findComponent(std::string_view name) const {
    for (const auto& component : m_components) {
        if (component.name == name) return &component;
    }
    return nullptr;
}

void NodeRegistry::registerNodeType(NodeTypeRegistration registration) {
    for (const auto& existing : m_nodeTypes) {
        if (existing.name == registration.name) return;
    }
    m_nodeTypes.push_back(std::move(registration));
}

const NodeTypeRegistration* NodeRegistry::findNodeType(std::string_view name) const {
    for (const auto& type : m_nodeTypes) {
        if (type.name == name) return &type;
    }
    return nullptr;
}

std::vector<std::string> NodeRegistry::nodeCategories() const {
    std::vector<std::string> categories;
    for (const auto& type : m_nodeTypes) {
        if (std::find(categories.begin(), categories.end(), type.category) == categories.end())
            categories.push_back(type.category);
    }
    return categories;
}

Entity NodeRegistry::createNode(Scene& scene, std::string_view typeName) const {
    const NodeTypeRegistration* type = findNodeType(typeName);
    if (!type || !type->create) {
        PHX_WARN("NodeRegistry", "unknown node type '" << typeName << "'");
        return {};
    }
    Entity entity = type->create(scene);
    if (entity.valid()) scene.updateTransforms();
    return entity;
}

void NodeRegistry::clear() {
    m_components.clear();
    m_nodeTypes.clear();
    m_builtinsRegistered = false;
}

void NodeRegistry::registerBuiltins() {
    if (m_builtinsRegistered) return;
    m_builtinsRegistered = true;

    // Core components (Name/Transform/Hierarchy are handled natively by Scene).
    registerComponent<NameComponent>("Name", false);
    registerComponent<TransformComponent>("Transform", false);
    registerComponent<HierarchyComponent>("Hierarchy", false);
    registerWithSerializer<VisibilityComponent>(
        *this, "Visibility", [](const VisibilityComponent& c) { return Json(c.visible); },
        [](const Json& j) { return VisibilityComponent{j.asBool(true)}; });

    // Camera and lights.
    registerWithSerializer<CameraComponent>(
        *this, "Camera3D",
        [](const CameraComponent& c) {
            Json json;
            json["fov"] = c.fovY;
            json["near"] = c.nearZ;
            json["far"] = c.farZ;
            json["active"] = c.active;
            return json;
        },
        [](const Json& j) {
            CameraComponent c;
            c.fovY = j["fov"].asFloat(c.fovY);
            c.nearZ = j["near"].asFloat(c.nearZ);
            c.farZ = j["far"].asFloat(c.farZ);
            c.active = j["active"].asBool(true);
            return c;
        });
    registerWithSerializer<DirectionalLightComponent>(
        *this, "DirectionalLight",
        [](const DirectionalLightComponent& c) {
            Json json;
            json["color"] = vec3ToJson(c.color);
            json["intensity"] = c.intensity;
            json["castShadows"] = c.castShadows;
            return json;
        },
        [](const Json& j) {
            DirectionalLightComponent c;
            c.color = vec3FromJson(j["color"]);
            c.intensity = j["intensity"].asFloat(c.intensity);
            c.castShadows = j["castShadows"].asBool(true);
            return c;
        });
    registerWithSerializer<PointLightComponent>(
        *this, "PointLight",
        [](const PointLightComponent& c) {
            Json json;
            json["color"] = vec3ToJson(c.color);
            json["intensity"] = c.intensity;
            json["range"] = c.range;
            return json;
        },
        [](const Json& j) {
            PointLightComponent c;
            c.color = vec3FromJson(j["color"]);
            c.intensity = j["intensity"].asFloat(c.intensity);
            c.range = j["range"].asFloat(c.range);
            return c;
        });
    registerWithSerializer<SpotLightComponent>(
        *this, "SpotLight",
        [](const SpotLightComponent& c) {
            Json json;
            json["color"] = vec3ToJson(c.color);
            json["intensity"] = c.intensity;
            json["range"] = c.range;
            json["innerAngle"] = c.innerAngle;
            json["outerAngle"] = c.outerAngle;
            return json;
        },
        [](const Json& j) {
            SpotLightComponent c;
            c.color = vec3FromJson(j["color"]);
            c.intensity = j["intensity"].asFloat(c.intensity);
            c.range = j["range"].asFloat(c.range);
            c.innerAngle = j["innerAngle"].asFloat(c.innerAngle);
            c.outerAngle = j["outerAngle"].asFloat(c.outerAngle);
            return c;
        });

    // Rendering.
    registerWithSerializer<MeshRendererComponent>(
        *this, "MeshRenderer",
        [](const MeshRendererComponent& c) {
            Json json;
            json["mesh"] = c.mesh;
            json["primitive"] = c.primitive;
            json["color"] = vec4ToJson(c.color);
            json["metallic"] = c.metallic;
            json["roughness"] = c.roughness;
            json["castShadows"] = c.castShadows;
            return json;
        },
        [](const Json& j) {
            MeshRendererComponent c;
            c.mesh = j["mesh"].asString();
            c.primitive = j["primitive"].asInt(0);
            c.color = vec4FromJson(j["color"]);
            c.metallic = j["metallic"].asFloat(0.0f);
            c.roughness = j["roughness"].asFloat(0.6f);
            c.castShadows = j["castShadows"].asBool(true);
            return c;
        });

    // World.
    registerWithSerializer<EnvironmentComponent>(
        *this, "WorldEnvironment",
        [](const EnvironmentComponent& c) {
            Json json;
            json["skyColor"] = vec3ToJson(c.skyColor);
            json["ambientColor"] = vec3ToJson(c.ambientColor);
            json["ambientIntensity"] = c.ambientIntensity;
            json["fogDensity"] = c.fogDensity;
            return json;
        },
        [](const Json& j) {
            EnvironmentComponent c;
            c.skyColor = vec3FromJson(j["skyColor"]);
            c.ambientColor = vec3FromJson(j["ambientColor"]);
            c.ambientIntensity = j["ambientIntensity"].asFloat(1.0f);
            c.fogDensity = j["fogDensity"].asFloat(0.0f);
            return c;
        });
    registerWithSerializer<AreaComponent>(
        *this, "Area3D",
        [](const AreaComponent& c) {
            Json json;
            json["halfExtents"] = vec3ToJson(c.halfExtents);
            json["trigger"] = c.trigger;
            return json;
        },
        [](const Json& j) {
            AreaComponent c;
            c.halfExtents = vec3FromJson(j["halfExtents"]);
            c.trigger = j["trigger"].asBool(true);
            return c;
        });

    // Scripting and audio.
    registerWithSerializer<ScriptComponent>(
        *this, "Script",
        [](const ScriptComponent& c) {
            Json json;
            json["source"] = c.source;
            return json;
        },
        [](const Json& j) { return ScriptComponent{j["source"].asString()}; });
    registerWithSerializer<AudioSourceComponent>(
        *this, "AudioSource",
        [](const AudioSourceComponent& c) {
            Json json;
            json["clip"] = c.clip;
            json["volume"] = c.volume;
            json["loop"] = c.loop;
            json["playOnStart"] = c.playOnStart;
            return json;
        },
        [](const Json& j) {
            AudioSourceComponent c;
            c.clip = j["clip"].asString();
            c.volume = j["volume"].asFloat(1.0f);
            c.loop = j["loop"].asBool(false);
            c.playOnStart = j["playOnStart"].asBool(true);
            return c;
        });

    // Physics.
    registerWithSerializer<RigidBody>(
        *this, "RigidBody",
        [](const RigidBody& c) {
            Json json;
            json["velocity"] = vec3ToJson(c.velocity);
            json["mass"] = c.mass;
            json["restitution"] = c.restitution;
            json["friction"] = c.friction;
            json["linearDamping"] = c.linearDamping;
            json["useGravity"] = c.useGravity;
            json["kinematic"] = c.kinematic;
            return json;
        },
        [](const Json& j) {
            RigidBody c;
            c.velocity = vec3FromJson(j["velocity"]);
            c.mass = j["mass"].asFloat(1.0f);
            c.restitution = j["restitution"].asFloat(0.3f);
            c.friction = j["friction"].asFloat(0.4f);
            c.linearDamping = j["linearDamping"].asFloat(0.01f);
            c.useGravity = j["useGravity"].asBool(true);
            c.kinematic = j["kinematic"].asBool(false);
            return c;
        });
    registerWithSerializer<BoxCollider>(
        *this, "BoxCollider",
        [](const BoxCollider& c) {
            Json json;
            json["halfExtents"] = vec3ToJson(c.halfExtents);
            json["offset"] = vec3ToJson(c.offset);
            return json;
        },
        [](const Json& j) {
            BoxCollider c;
            c.halfExtents = vec3FromJson(j["halfExtents"]);
            c.offset = vec3FromJson(j["offset"]);
            return c;
        });
    registerWithSerializer<SphereCollider>(
        *this, "SphereCollider",
        [](const SphereCollider& c) {
            Json json;
            json["radius"] = c.radius;
            json["offset"] = vec3ToJson(c.offset);
            return json;
        },
        [](const Json& j) {
            SphereCollider c;
            c.radius = j["radius"].asFloat(0.5f);
            c.offset = vec3FromJson(j["offset"]);
            return c;
        });
    registerWithSerializer<CharacterController>(
        *this, "CharacterController",
        [](const CharacterController& c) {
            Json json;
            json["moveSpeed"] = c.moveSpeed;
            json["jumpSpeed"] = c.jumpSpeed;
            json["gravity"] = c.gravity;
            json["radius"] = c.radius;
            json["height"] = c.height;
            return json;
        },
        [](const Json& j) {
            CharacterController c;
            c.moveSpeed = j["moveSpeed"].asFloat(5.0f);
            c.jumpSpeed = j["jumpSpeed"].asFloat(6.0f);
            c.gravity = j["gravity"].asFloat(-20.0f);
            c.radius = j["radius"].asFloat(0.35f);
            c.height = j["height"].asFloat(1.6f);
            return c;
        });

    // --- node types --------------------------------------------------------
    const auto node = [this](const char* name, const char* category, const char* description,
                             std::function<Entity(Scene&)> create) {
        registerNodeType({name, category, description, std::move(create)});
    };

    node("Node3D", "Core", "Empty transform node",
         [](Scene& scene) { return scene.createEntity("Node3D"); });
    node("Camera3D", "3D", "Perspective camera",
         [](Scene& scene) {
             const Entity e = scene.createEntity("Camera3D");
             scene.world().add<CameraComponent>(e);
             return e;
         });
    node("MeshInstance3D", "3D", "Draws a primitive or mesh asset",
         [](Scene& scene) {
             const Entity e = scene.createEntity("MeshInstance3D");
             scene.world().add<MeshRendererComponent>(e);
             return e;
         });
    node("DirectionalLight3D", "Lighting", "Sun-like directional light",
         [](Scene& scene) {
             const Entity e = scene.createEntity("DirectionalLight3D");
             scene.world().add<DirectionalLightComponent>(e);
             return e;
         });
    node("PointLight3D", "Lighting", "Omnidirectional point light",
         [](Scene& scene) {
             const Entity e = scene.createEntity("PointLight3D");
             scene.world().add<PointLightComponent>(e);
             return e;
         });
    node("SpotLight3D", "Lighting", "Cone-shaped spot light",
         [](Scene& scene) {
             const Entity e = scene.createEntity("SpotLight3D");
             scene.world().add<SpotLightComponent>(e);
             return e;
         });
    node("WorldEnvironment", "World", "Global environment settings",
         [](Scene& scene) {
             const Entity e = scene.createEntity("WorldEnvironment");
             scene.world().add<EnvironmentComponent>(e);
             return e;
         });
    node("RigidBody3D", "Physics", "Dynamic rigid body with a box collider",
         [](Scene& scene) {
             const Entity e = scene.createEntity("RigidBody3D");
             scene.world().add<RigidBody>(e);
             scene.world().add<BoxCollider>(e);
             return e;
         });
    node("StaticBody3D", "Physics", "Static collision body",
         [](Scene& scene) {
             const Entity e = scene.createEntity("StaticBody3D");
             scene.world().add<BoxCollider>(e);
             return e;
         });
    node("CharacterBody3D", "Physics", "Character controller body",
         [](Scene& scene) {
             const Entity e = scene.createEntity("CharacterBody3D");
             scene.world().add<CharacterController>(e);
             return e;
         });
    node("CollisionShape3D", "Physics", "Box collision shape",
         [](Scene& scene) {
             const Entity e = scene.createEntity("CollisionShape3D");
             scene.world().add<BoxCollider>(e);
             return e;
         });
    node("Area3D", "Physics", "Trigger volume",
         [](Scene& scene) {
             const Entity e = scene.createEntity("Area3D");
             scene.world().add<AreaComponent>(e);
             return e;
         });
    node("ScriptNode", "Scripting", "Entity running a Lua script",
         [](Scene& scene) {
             const Entity e = scene.createEntity("ScriptNode");
             scene.world().add<ScriptComponent>(e);
             return e;
         });
    node("AudioSource3D", "Audio", "Positional audio source",
         [](Scene& scene) {
             const Entity e = scene.createEntity("AudioSource3D");
             scene.world().add<AudioSourceComponent>(e);
             return e;
         });
}

void applyRegistrySerializers(const NodeRegistry& registry, Scene& scene) {
    for (const ComponentRegistration& component : registry.components()) {
        if (!component.hasSerializer()) continue;
        scene.registerComponentSerializer({component.name, component.save, component.load});
    }
}

} // namespace phx
