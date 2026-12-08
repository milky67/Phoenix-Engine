#include "phoenix/editor/Editor.hpp"

#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"

#include <algorithm>

namespace phx {

// ---------------------------------------------------------------------------
// CommandStack
// ---------------------------------------------------------------------------
void CommandStack::execute(std::unique_ptr<EditorCommand> command) {
    if (!command) return;
    command->execute();
    m_redo.clear();
    m_undo.push_back(std::move(command));
}

bool CommandStack::undo() {
    if (m_undo.empty()) return false;
    auto command = std::move(m_undo.back());
    m_undo.pop_back();
    command->undo();
    m_redo.push_back(std::move(command));
    return true;
}

bool CommandStack::redo() {
    if (m_redo.empty()) return false;
    auto command = std::move(m_redo.back());
    m_redo.pop_back();
    command->execute();
    m_undo.push_back(std::move(command));
    return true;
}

void CommandStack::clear() {
    m_undo.clear();
    m_redo.clear();
}

const char* CommandStack::nextUndoName() const {
    return m_undo.empty() ? "" : m_undo.back()->name();
}

const char* CommandStack::nextRedoName() const {
    return m_redo.empty() ? "" : m_redo.back()->name();
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------
namespace {

// Structural changes (create/delete/reparent) are undone by restoring a
// serialized scene snapshot: simple, robust and always consistent.
class SceneSnapshotCommand final : public EditorCommand {
public:
    SceneSnapshotCommand(Scene& scene, std::string before, std::string after, std::string name,
                         std::function<void()> onRestore = {})
        : m_scene(scene),
          m_before(std::move(before)),
          m_after(std::move(after)),
          m_name(std::move(name)),
          m_onRestore(std::move(onRestore)) {}

    void execute() override {
        // The operation was already applied when the command was created;
        // only redo needs to restore the "after" snapshot.
        if (m_firstExecute) {
            m_firstExecute = false;
            return;
        }
        restore(m_after);
    }
    void undo() override { restore(m_before); }
    [[nodiscard]] const char* name() const override { return m_name.c_str(); }

private:
    void restore(const std::string& snapshot) {
        m_scene.deserialize(snapshot);
        if (m_onRestore) m_onRestore();
    }

    Scene& m_scene;
    std::string m_before;
    std::string m_after;
    std::string m_name;
    std::function<void()> m_onRestore;
    bool m_firstExecute = true;
};

class TransformCommand final : public EditorCommand {
public:
    TransformCommand(Scene& scene, Entity entity, Transform before, Transform after)
        : m_scene(scene), m_entity(entity), m_before(before), m_after(after) {}

    void execute() override { apply(m_after); }
    void undo() override { apply(m_before); }
    [[nodiscard]] const char* name() const override { return "Set Transform"; }

private:
    void apply(const Transform& transform) {
        if (auto* component = m_scene.world().get<TransformComponent>(m_entity)) {
            component->local = transform;
            m_scene.updateTransforms();
        }
    }

    Scene& m_scene;
    Entity m_entity;
    Transform m_before;
    Transform m_after;
};

class RenameCommand final : public EditorCommand {
public:
    RenameCommand(Scene& scene, Entity entity, std::string before, std::string after)
        : m_scene(scene),
          m_entity(entity),
          m_before(std::move(before)),
          m_after(std::move(after)) {}

    void execute() override { apply(m_after); }
    void undo() override { apply(m_before); }
    [[nodiscard]] const char* name() const override { return "Rename Entity"; }

private:
    void apply(const std::string& name) {
        if (auto* component = m_scene.world().get<NameComponent>(m_entity))
            component->name = name;
    }

    Scene& m_scene;
    Entity m_entity;
    std::string m_before;
    std::string m_after;
};

} // namespace

// ---------------------------------------------------------------------------
// Editor
// ---------------------------------------------------------------------------
Editor::Editor(Scene& scene, NodeRegistry& registry) : m_scene(scene), m_registry(registry) {
    m_lastSnapshot = m_scene.serialize();
}

void Editor::select(Entity entity) {
    m_selection.clear();
    if (m_scene.world().alive(entity)) m_selection.push_back(entity);
}

void Editor::addToSelection(Entity entity) {
    if (!m_scene.world().alive(entity) || isSelected(entity)) return;
    m_selection.push_back(entity);
}

void Editor::clearSelection() { m_selection.clear(); }

Entity Editor::selected() const { return m_selection.empty() ? Entity{} : m_selection.front(); }

bool Editor::isSelected(Entity entity) const {
    return std::find(m_selection.begin(), m_selection.end(), entity) != m_selection.end();
}

Entity Editor::createNode(std::string_view typeName) {
    const std::string before = m_scene.serialize();
    const Entity entity = m_registry.createNode(m_scene, typeName);
    if (!entity.valid()) return {};
    const std::string after = m_scene.serialize();
    m_commands.execute(std::make_unique<SceneSnapshotCommand>(m_scene, before, after,
                                                              "Create Node"));
    select(entity);
    return entity;
}

bool Editor::deleteEntity(Entity entity) {
    if (!m_scene.world().alive(entity)) return false;
    const std::string before = m_scene.serialize();
    m_scene.destroyEntity(entity);
    if (entity == selected()) clearSelection();
    m_selection.erase(std::remove(m_selection.begin(), m_selection.end(), entity),
                      m_selection.end());
    const std::string after = m_scene.serialize();
    m_commands.execute(std::make_unique<SceneSnapshotCommand>(m_scene, before, after,
                                                              "Delete Node"));
    return true;
}

bool Editor::renameEntity(Entity entity, std::string name) {
    auto* component = m_scene.world().get<NameComponent>(entity);
    if (!component) return false;
    const std::string before = component->name;
    if (before == name) return true;
    m_commands.execute(std::make_unique<RenameCommand>(m_scene, entity, before, std::move(name)));
    return true;
}

bool Editor::setTransform(Entity entity, const Transform& transform) {
    auto* component = m_scene.world().get<TransformComponent>(entity);
    if (!component) return false;
    const Transform before = component->local;
    m_commands.execute(
        std::make_unique<TransformCommand>(m_scene, entity, before, transform));
    return true;
}

bool Editor::reparent(Entity child, Entity parent) {
    if (!m_scene.world().alive(child)) return false;
    const std::string before = m_scene.serialize();
    m_scene.setParent(child, parent);
    const std::string after = m_scene.serialize();
    if (before == after) return false;
    m_commands.execute(
        std::make_unique<SceneSnapshotCommand>(m_scene, before, after, "Reparent Node"));
    return true;
}

bool Editor::undo() {
    const bool ok = m_commands.undo();
    pruneSelection();
    return ok;
}

bool Editor::redo() {
    const bool ok = m_commands.redo();
    pruneSelection();
    return ok;
}

void Editor::pruneSelection() {
    m_selection.erase(
        std::remove_if(m_selection.begin(), m_selection.end(),
                       [this](Entity entity) { return !m_scene.world().alive(entity); }),
        m_selection.end());
}

void Editor::play() {
    if (m_playing) return;
    m_playSnapshot = m_scene.serialize();
    m_playing = true;
    PHX_INFO("Editor", "play mode started");
}

void Editor::stop() {
    if (!m_playing) return;
    m_scene.deserialize(m_playSnapshot);
    m_playing = false;
    clearSelection();
    PHX_INFO("Editor", "play mode stopped - scene restored");
}

bool Editor::saveScene(const std::string& path) {
    if (!fs::writeText(path, m_scene.serialize())) return false;
    PHX_INFO("Editor", "scene saved to '" << path << "'");
    return true;
}

bool Editor::loadScene(const std::string& path) {
    const auto text = fs::readText(path);
    if (!text) return false;
    if (!m_scene.deserialize(*text)) return false;
    clearSelection();
    m_commands.clear();
    PHX_INFO("Editor", "scene loaded from '" << path << "'");
    return true;
}

bool Editor::newScene() {
    m_scene.clear();
    clearSelection();
    m_commands.clear();
    return true;
}

std::vector<Editor::ComponentInfo> Editor::inspect(Entity entity) const {
    std::vector<ComponentInfo> info;
    if (!m_scene.world().alive(entity)) return info;
    for (const ComponentRegistration& component : m_registry.components()) {
        if (!m_scene.world().hasComponentByTypeId(entity, component.type)) continue;
        ComponentInfo entry;
        entry.name = component.name;
        if (component.type == typeId<TransformComponent>()) {
            const auto* transform = m_scene.world().get<TransformComponent>(entity);
            const Vec3& p = transform->local.position;
            const Vec3 s = transform->local.scale;
            Json json;
            json["position"] = Json::Array{p.x, p.y, p.z};
            json["scale"] = Json::Array{s.x, s.y, s.z};
            entry.summary = json.dump(0);
        } else if (component.save) {
            const Json json = component.save(m_scene.world(), entity);
            entry.summary = json.dump(0);
        }
        info.push_back(std::move(entry));
    }
    return info;
}

} // namespace phx
