#pragma once

#include "phoenix/core/Types.hpp"

#include <string>
#include <vector>

namespace phx {

// Honest implementation status of an engine feature. Never mark something
// ProductionReady without real verification (tests + runtime evidence).
enum class FeatureStatus : u8 {
    Planned = 0,   // specified, not started
    Prototype,     // partial / unverified implementation
    Implemented,   // compiles and does the job, not fully tested
    Tested,        // covered by automated tests
    ProductionReady // tested + runtime verified on target platforms
};

[[nodiscard]] const char* toString(FeatureStatus status);

struct Feature {
    std::string name;
    std::string module;
    FeatureStatus status = FeatureStatus::Planned;
    std::vector<std::string> dependencies;
    bool tests = false;
    bool runtimeSupport = false; // runs on a real device/host
    bool editorSupport = false;
    std::string notes;
};

// Runtime-queryable registry of engine features. The editor's "Feature
// Browser" panel and docs/FEATURES.md are generated from this data.
class FeatureRegistry {
public:
    static FeatureRegistry& instance();

    void add(Feature feature);
    [[nodiscard]] const Feature* find(std::string_view name) const;
    [[nodiscard]] const std::vector<Feature>& features() const { return m_features; }
    [[nodiscard]] usize count(FeatureStatus status) const;

    // Markdown table grouped by module.
    [[nodiscard]] std::string toMarkdown() const;

    // Registers this engine's actual feature set (idempotent).
    void registerBuiltins();
    [[nodiscard]] bool builtinsRegistered() const { return m_builtinsRegistered; }
    void clear();

private:
    FeatureRegistry() = default;
    std::vector<Feature> m_features;
    bool m_builtinsRegistered = false;
};

} // namespace phx
