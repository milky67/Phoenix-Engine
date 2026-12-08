#include "phoenix/scene/Scene.hpp"

#include "phoenix/core/Log.hpp"

#include <algorithm>

namespace phx {

Entity Scene::createEntity(std::string_view name) {
    const Entity entity = m_world.create();
    m_world.add<NameComponent>(entity, NameComponent{std::string(name)});
    m_world.add<TransformComponent>(entity);
    m_world.add<HierarchyComponent>(entity);
    m_entities.push_back(entity);
    return entity;
}

void Scene::destroyEntity(Entity entity) {
    if (!m_world.alive(entity)) return;

    // Detach from parent first so no sibling list keeps a dangling id.
    if (HierarchyComponent* hierarchy = m_world.get<HierarchyComponent>(entity)) {
        if (m_world.alive(hierarchy->parent)) {
            if (HierarchyComponent* parent = m_world.get<HierarchyComponent>(hierarchy->parent)) {
                auto& siblings = parent->children;
                siblings.erase(std::remove(siblings.begin(), siblings.end(), entity),
                               siblings.end());
            }
        }
    }

    std::vector<Entity> descendants;
    collectDescendants(entity, descendants);
    // Deepest first.
    for (auto it = descendants.rbegin(); it != descendants.rend(); ++it) {
        if (m_world.alive(*it)) m_world.destroy(*it);
    }
    m_world.destroy(entity);

    const auto eraseFromList = [this](Entity e) {
        m_entities.erase(std::remove(m_entities.begin(), m_entities.end(), e), m_entities.end());
    };
    for (const Entity descendant : descendants) eraseFromList(descendant);
    eraseFromList(entity);
}

void Scene::setParent(Entity child, Entity parent) {
    if (!m_world.alive(child)) return;
    if (parent.valid() && (!m_world.alive(parent) || parent == child)) return;
    if (parent.valid() && isAncestorOf(child, parent)) {
        PHX_WARN("Scene", "setParent would create a cycle");
        return;
    }
    auto* childHierarchy = m_world.get<HierarchyComponent>(child);
    if (!childHierarchy) return;
    if (m_world.alive(childHierarchy->parent)) {
        if (auto* oldParent = m_world.get<HierarchyComponent>(childHierarchy->parent)) {
            auto& siblings = oldParent->children;
            siblings.erase(std::remove(siblings.begin(), siblings.end(), child), siblings.end());
        }
    }
    childHierarchy->parent = parent;
    if (parent.valid()) {
        if (auto* parentHierarchy = m_world.get<HierarchyComponent>(parent))
            parentHierarchy->children.push_back(child);
    }
}

void Scene::clear() {
    m_world.clear();
    m_entities.clear();
}

std::vector<Entity> Scene::roots() const {
    std::vector<Entity> result;
    for (const Entity entity : m_entities) {
        if (!m_world.alive(entity)) continue;
        const auto* hierarchy = m_world.get<HierarchyComponent>(entity);
        if (!hierarchy || !m_world.alive(hierarchy->parent)) result.push_back(entity);
    }
    return result;
}

Entity Scene::findByName(std::string_view name) const {
    for (const Entity entity : m_entities) {
        if (!m_world.alive(entity)) continue;
        const auto* n = m_world.get<NameComponent>(entity);
        if (n && n->name == name) return entity;
    }
    return {};
}

void Scene::updateTransforms() {
    for (const Entity root : roots()) updateTransformsRecursive(root, Mat4::identity());
}

void Scene::updateTransformsRecursive(Entity entity, const Mat4& parentWorld) {
    Mat4 world = parentWorld;
    if (TransformComponent* tc = m_world.get<TransformComponent>(entity)) {
        tc->world = parentWorld * tc->local.matrix();
        world = tc->world;
    }
    if (const HierarchyComponent* hierarchy = m_world.get<HierarchyComponent>(entity)) {
        for (const Entity child : hierarchy->children) {
            if (m_world.alive(child)) updateTransformsRecursive(child, world);
        }
    }
}

void Scene::collectDescendants(Entity entity, std::vector<Entity>& out) const {
    const auto* hierarchy = m_world.get<HierarchyComponent>(entity);
    if (!hierarchy) return;
    for (const Entity child : hierarchy->children) {
        if (!m_world.alive(child)) continue;
        out.push_back(child);
        collectDescendants(child, out);
    }
}

bool Scene::isAncestorOf(Entity ancestor, Entity entity) const {
    while (entity.valid() && m_world.alive(entity)) {
        if (entity == ancestor) return true;
        const auto* hierarchy = m_world.get<HierarchyComponent>(entity);
        if (!hierarchy) break;
        entity = hierarchy->parent;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Serialization
// ---------------------------------------------------------------------------
Json Scene::toJson() const {
    Json root;
    root["version"] = 1;
    Json entities = Json::Array{};

    // Stable id per entity = position in the saved list.
    std::vector<Entity> saved;
    saved.reserve(m_entities.size());
    for (const Entity e : m_entities)
        if (m_world.alive(e)) saved.push_back(e);

    auto idOf = [&saved](Entity e) -> i32 {
        const auto it = std::find(saved.begin(), saved.end(), e);
        return it == saved.end() ? -1 : static_cast<i32>(it - saved.begin());
    };

    for (const Entity entity : saved) {
        Json entry;
        entry["id"] = idOf(entity);
        if (const auto* name = m_world.get<NameComponent>(entity)) entry["name"] = name->name;
        if (const auto* hierarchy = m_world.get<HierarchyComponent>(entity))
            entry["parent"] = idOf(hierarchy->parent);
        if (const auto* transform = m_world.get<TransformComponent>(entity)) {
            Json t;
            t["position"] = Json::Array{transform->local.position.x, transform->local.position.y,
                                        transform->local.position.z};
            t["rotation"] = Json::Array{transform->local.rotation.x, transform->local.rotation.y,
                                        transform->local.rotation.z, transform->local.rotation.w};
            t["scale"] = Json::Array{transform->local.scale.x, transform->local.scale.y,
                                     transform->local.scale.z};
            entry["transform"] = t;
        }
        if (const auto* visibility = m_world.get<VisibilityComponent>(entity))
            entry["visible"] = visibility->visible;

        Json components;
        for (const auto& serializer : m_serializers) {
            Json value = serializer.save(m_world, entity);
            if (!value.isNull()) components[serializer.name] = std::move(value);
        }
        if (components.size() > 0) entry["components"] = components;
        entities.push(std::move(entry));
    }
    root["entities"] = std::move(entities);
    return root;
}

bool Scene::fromJson(const Json& json) {
    if (!json.isObject() || !json["entities"].isArray()) {
        PHX_ERROR("Scene", "invalid scene document: missing entities array");
        return false;
    }
    clear();
    std::vector<Entity> byId;
    const Json& entities = json["entities"];

    for (usize i = 0; i < entities.size(); ++i) {
        const Json& entry = entities.at(i);
        const std::string name = entry["name"].asString("Entity");
        const Entity entity = createEntity(name);
        byId.push_back(entity);

        if (entry.contains("transform")) {
            const Json& t = entry["transform"];
            if (auto* transform = m_world.get<TransformComponent>(entity)) {
                const Json& p = t["position"];
                const Json& r = t["rotation"];
                const Json& s = t["scale"];
                transform->local.position = {p.at(0).asFloat(), p.at(1).asFloat(),
                                             p.at(2).asFloat()};
                transform->local.rotation = {r.at(0).asFloat(), r.at(1).asFloat(),
                                             r.at(2).asFloat(), r.at(3).asFloat(1.0f)};
                transform->local.scale = {s.at(0).asFloat(1.0f), s.at(1).asFloat(1.0f),
                                          s.at(2).asFloat(1.0f)};
            }
        }
        if (entry.contains("visible")) {
            m_world.add<VisibilityComponent>(entity,
                                             VisibilityComponent{entry["visible"].asBool(true)});
        }
    }

    // Parent links after all entities exist.
    for (usize i = 0; i < entities.size(); ++i) {
        const Json& entry = entities.at(i);
        const i32 parentId = entry["parent"].asInt(-1);
        if (parentId >= 0 && static_cast<usize>(parentId) < byId.size())
            setParent(byId[i], byId[static_cast<usize>(parentId)]);
    }

    // Custom components.
    for (usize i = 0; i < entities.size(); ++i) {
        const Json& components = entities.at(i)["components"];
        if (!components.isObject()) continue;
        for (const auto& serializer : m_serializers) {
            if (components.contains(serializer.name)) {
                serializer.load(m_world, byId[i], components[serializer.name]);
            }
        }
    }

    updateTransforms();
    return true;
}

bool Scene::deserialize(std::string_view text) {
    std::string error;
    const auto json = Json::parse(text, &error);
    if (!json) {
        PHX_ERROR("Scene", "failed to parse scene: " << error);
        return false;
    }
    return fromJson(*json);
}

void Scene::registerComponentSerializer(ComponentSerializer serializer) {
    m_serializers.push_back(std::move(serializer));
}

} // namespace phx
