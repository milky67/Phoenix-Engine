#pragma once

#include "phoenix/core/Json.hpp"
#include "phoenix/scene/NodeRegistry.hpp"
#include "phoenix/scene/Scene.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace phx {

// Undoable editor operation.
class EditorCommand {
public:
    virtual ~EditorCommand() = default;
    virtual void execute() = 0;
    virtual void undo() = 0;
    [[nodiscard]] virtual const char* name() const = 0;
};

// Undo/redo stack. Commands are owned and executed by the stack.
class CommandStack {
public:
    void execute(std::unique_ptr<EditorCommand> command);
    bool undo();
    bool redo();
    void clear();

    [[nodiscard]] bool canUndo() const { return !m_undo.empty(); }
    [[nodiscard]] bool canRedo() const { return !m_redo.empty(); }
    [[nodiscard]] usize undoCount() const { return m_undo.size(); }
    [[nodiscard]] usize redoCount() const { return m_redo.size(); }
    [[nodiscard]] const char* nextUndoName() const;
    [[nodiscard]] const char* nextRedoName() const;

private:
    std::vector<std::unique_ptr<EditorCommand>> m_undo;
    std::vector<std::unique_ptr<EditorCommand>> m_redo;
};

// Editor state on top of a scene: selection, undo/redo, play mode,
// inspection. The GUI (ImGui) frontend and the terminal editor share this
// core, so behaviour is identical in both.
class Editor {
public:
    Editor(Scene& scene, NodeRegistry& registry);

    // --- selection ---------------------------------------------------------
    void select(Entity entity);
    void addToSelection(Entity entity);
    void clearSelection();
    [[nodiscard]] Entity selected() const;
    [[nodiscard]] bool isSelected(Entity entity) const;
    [[nodiscard]] const std::vector<Entity>& selection() const { return m_selection; }

    // --- undoable operations ------------------------------------------------
    Entity createNode(std::string_view typeName);
    bool deleteEntity(Entity entity);
    bool renameEntity(Entity entity, std::string name);
    bool setTransform(Entity entity, const Transform& transform);
    bool reparent(Entity child, Entity parent);
    bool undo();
    bool redo();
    [[nodiscard]] CommandStack& commands() { return m_commands; }
    [[nodiscard]] const CommandStack& commands() const { return m_commands; }

    // --- play mode ----------------------------------------------------------
    void play();
    void stop();
    [[nodiscard]] bool playing() const { return m_playing; }

    // --- scene I/O ------------------------------------------------------------
    bool saveScene(const std::string& path);
    bool loadScene(const std::string& path);
    bool newScene();

    // --- inspector ------------------------------------------------------------
    struct ComponentInfo {
        std::string name;
        std::string summary;
    };
    [[nodiscard]] std::vector<ComponentInfo> inspect(Entity entity) const;

    [[nodiscard]] Scene& scene() { return m_scene; }
    [[nodiscard]] const Scene& scene() const { return m_scene; }
    [[nodiscard]] NodeRegistry& registry() { return m_registry; }

private:
    void snapshotInto(std::string& storage);
    void pruneSelection();

    Scene& m_scene;
    NodeRegistry& m_registry;
    CommandStack m_commands;
    std::vector<Entity> m_selection;
    bool m_playing = false;
    std::string m_playSnapshot;
    std::string m_lastSnapshot;
};

} // namespace phx
