// Phoenix terminal editor.
//
// A working editor shell over the engine: hierarchy listing, node creation,
// selection, inspector, transform editing, parenting, undo/redo, play mode,
// scene save/load and a Lua console. The ImGui frontend uses the same
// phx::Editor core.

#include "phoenix/core/FeatureRegistry.hpp"
#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"
#include "phoenix/editor/Editor.hpp"
#include "phoenix/scene/NodeRegistry.hpp"
#include "phoenix/scene/Scene.hpp"

#if PHX_HAS_LUA
#include "phoenix/scripting/ScriptEngine.hpp"
#endif

#include <cstdlib>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace phx;

namespace {

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream stream(line);
    std::string token;
    while (stream >> token) tokens.push_back(token);
    return tokens;
}

std::string joinFrom(const std::vector<std::string>& tokens, usize start) {
    std::string result;
    for (usize i = start; i < tokens.size(); ++i) {
        if (!result.empty()) result.push_back(' ');
        result += tokens[i];
    }
    return result;
}

bool toFloat(const std::string& text, f32& out) {
    char* end = nullptr;
    const f32 value = std::strtof(text.c_str(), &end);
    if (end == text.c_str() || *end != '\0') return false;
    out = value;
    return true;
}

Entity resolveEntity(Scene& scene, const std::string& token) {
    if (token.size() > 1 && token[0] == '#') {
        char* end = nullptr;
        const long index = std::strtol(token.c_str() + 1, &end, 10);
        if (end && *end == '\0' && index >= 0 &&
            static_cast<usize>(index) < scene.entities().size())
            return scene.entities()[static_cast<usize>(index)];
        return {};
    }
    return scene.findByName(token);
}

std::string entityLabel(const Scene& scene, Entity entity, usize index) {
    const auto* name = scene.world().get<NameComponent>(entity);
    return "#" + std::to_string(index) + " " + (name ? name->name : "<unnamed>");
}

void printHelp() {
    std::cout <<
        "commands:\n"
        "  add <NodeType>          create a node (see 'nodes')\n"
        "  nodes                   list creatable node types\n"
        "  ls                      list entities\n"
        "  select <name|#index>    select an entity\n"
        "  inspect [name|#index]   show components of selection/entity\n"
        "  rename <name>           rename selection\n"
        "  pos <x> <y> <z>         set local position\n"
        "  rot <x> <y> <z>         set rotation (degrees)\n"
        "  scale <x> <y> <z>       set local scale\n"
        "  parent <child> <parent> reparent (use 'none' to detach)\n"
        "  del                     delete selection\n"
        "  undo / redo             command history\n"
        "  play / stop             play mode (scene is restored on stop)\n"
        "  save <path> / load <path> / new\n"
        "  script <file.lua>       attach a Lua script to the selection\n"
        "  tick <dt>               run script on_start/on_update\n"
        "  lua <code>              run Lua in the console\n"
        "  features                feature registry summary\n"
        "  help / quit\n";
}

} // namespace

int main(int argc, char** argv) {
    Log::init("Phoenix Editor");

    NodeRegistry& registry = NodeRegistry::instance();
    registry.registerBuiltins();

    Scene scene;
    applyRegistrySerializers(registry, scene);
    Editor editor(scene, registry);

#if PHX_HAS_LUA
    ScriptEngine scripts;
    scripts.init(scene);
#endif

    if (argc > 1) editor.loadScene(argv[1]);

    std::cout << "Phoenix Engine terminal editor - type 'help' for commands\n";
    std::string line;
    while (true) {
        std::cout << "phoenix> " << std::flush;
        if (!std::getline(std::cin, line)) break;
        const std::vector<std::string> args = tokenize(line);
        if (args.empty()) continue;
        const std::string& command = args[0];

        if (command == "quit" || command == "exit") {
            break;
        } else if (command == "help") {
            printHelp();
        } else if (command == "nodes") {
            std::string category;
            for (const auto& type : registry.nodeTypes()) {
                if (type.category != category) {
                    category = type.category;
                    std::cout << '[' << category << "]\n";
                }
                std::cout << "  " << type.name << " - " << type.description << '\n';
            }
        } else if (command == "add" && args.size() >= 2) {
            const Entity entity = editor.createNode(args[1]);
            if (!entity.valid()) {
                std::cout << "unknown node type '" << args[1] << "'\n";
            } else {
                const auto entities = scene.entities();
                const auto it = std::find(entities.begin(), entities.end(), entity);
                const auto index = static_cast<usize>(std::distance(entities.begin(), it));
                std::cout << "created " << entityLabel(scene, entity, index) << '\n';
            }
        } else if (command == "ls" || command == "tree") {
            // Hierarchy tree: roots with indented children.
            const auto entities = scene.entities();
            std::vector<bool> visited(entities.size(), false);
            std::function<void(Entity, int)> printNode = [&](Entity entity, int depth) {
                const auto it = std::find(entities.begin(), entities.end(), entity);
                if (it == entities.end()) return;
                const auto index = static_cast<usize>(std::distance(entities.begin(), it));
                if (visited[index]) return;
                visited[index] = true;
                std::cout << std::string(static_cast<usize>(depth) * 2, ' ')
                          << (editor.isSelected(entity) ? "* " : "- ")
                          << entityLabel(scene, entity, index) << '\n';
                if (const auto* hierarchy = scene.world().get<HierarchyComponent>(entity)) {
                    for (const Entity child : hierarchy->children)
                        if (scene.world().alive(child)) printNode(child, depth + 1);
                }
            };
            for (const Entity root : scene.roots()) printNode(root, 0);
            // Orphans (stale hierarchy links) are still listed.
            for (usize i = 0; i < entities.size(); ++i)
                if (!visited[i]) printNode(entities[i], 0);
            std::cout << entities.size() << " entities\n";
        } else if (command == "select" && args.size() >= 2) {
            const Entity entity = resolveEntity(scene, args[1]);
            if (entity.valid()) {
                editor.select(entity);
                std::cout << "selected " << args[1] << '\n';
            } else {
                std::cout << "no entity named '" << args[1] << "'\n";
            }
        } else if (command == "inspect") {
            const Entity entity = args.size() >= 2 ? resolveEntity(scene, args[1])
                                                   : editor.selected();
            if (!entity.valid()) {
                std::cout << "nothing selected\n";
                continue;
            }
            std::cout << "entity " << entity.index << ':' << entity.generation << '\n';
            for (const auto& component : editor.inspect(entity)) {
                std::cout << "  [" << component.name << ']';
                if (!component.summary.empty()) std::cout << ' ' << component.summary;
                std::cout << '\n';
            }
        } else if (command == "rename" && args.size() >= 2) {
            if (editor.selected().valid() && editor.renameEntity(editor.selected(), joinFrom(args, 1)))
                std::cout << "renamed\n";
            else
                std::cout << "rename failed\n";
        } else if ((command == "pos" || command == "rot" || command == "scale") &&
                   args.size() >= 4) {
            const Entity entity = editor.selected();
            if (!entity.valid()) {
                std::cout << "nothing selected\n";
                continue;
            }
            f32 x = 0, y = 0, z = 0;
            if (!toFloat(args[1], x) || !toFloat(args[2], y) || !toFloat(args[3], z)) {
                std::cout << "expected three numbers\n";
                continue;
            }
            auto* component = scene.world().get<TransformComponent>(entity);
            Transform transform = component->local;
            if (command == "pos") transform.position = {x, y, z};
            else if (command == "rot") transform.rotation = Quat::fromEuler({radians(x), radians(y), radians(z)});
            else transform.scale = {x, y, z};
            editor.setTransform(entity, transform);
        } else if (command == "parent" && args.size() >= 3) {
            const Entity child = resolveEntity(scene, args[1]);
            Entity parent{};
            if (args[2] != "none") {
                parent = resolveEntity(scene, args[2]);
                if (!parent.valid()) {
                    std::cout << "unknown parent '" << args[2] << "'\n";
                    continue;
                }
            }
            std::cout << (editor.reparent(child, parent) ? "reparented\n" : "reparent failed\n");
        } else if (command == "del") {
            std::cout << (editor.deleteEntity(editor.selected()) ? "deleted\n" : "nothing selected\n");
        } else if (command == "undo") {
            std::cout << (editor.undo() ? "undone\n" : "nothing to undo\n");
        } else if (command == "redo") {
            std::cout << (editor.redo() ? "redone\n" : "nothing to redo\n");
        } else if (command == "play") {
            editor.play();
        } else if (command == "stop") {
            editor.stop();
        } else if (command == "save" && args.size() >= 2) {
            std::cout << (editor.saveScene(args[1]) ? "saved\n" : "save failed\n");
        } else if (command == "load" && args.size() >= 2) {
            std::cout << (editor.loadScene(args[1]) ? "loaded\n" : "load failed\n");
        } else if (command == "new") {
            editor.newScene();
            std::cout << "new scene\n";
        } else if (command == "features") {
            auto& features = FeatureRegistry::instance();
            features.registerBuiltins();
            for (const auto status : {FeatureStatus::ProductionReady, FeatureStatus::Tested,
                                      FeatureStatus::Implemented, FeatureStatus::Prototype,
                                      FeatureStatus::Planned}) {
                std::cout << toString(status) << ": " << features.count(status) << '\n';
            }
#if PHX_HAS_LUA
        } else if (command == "script" && args.size() >= 2) {
            if (!editor.selected().valid()) {
                std::cout << "nothing selected\n";
            } else {
                std::cout << (scripts.attach(editor.selected(), args[1]) ? "script attached\n"
                                                                       : "attach failed: " + scripts.lastError() + "\n");
            }
        } else if (command == "tick" && args.size() >= 2) {
            f32 dt = 0.016f;
            toFloat(args[1], dt);
            scripts.update(dt);
        } else if (command == "lua") {
            const std::string code = joinFrom(args, 1);
            if (!scripts.runString(code)) std::cout << "lua error: " << scripts.lastError() << '\n';
#endif
        } else {
            std::cout << "unknown or incomplete command '" << command << "' (try 'help')\n";
        }
    }

    std::cout << "bye\n";
    return 0;
}
