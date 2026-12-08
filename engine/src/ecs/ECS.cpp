#include "phoenix/ecs/ECS.hpp"

namespace phx {

void* World::componentByTypeId(Entity entity, TypeId type) {
    const auto it = m_pools.find(type);
    return it == m_pools.end() ? nullptr : it->second->getErased(entity);
}

bool World::hasComponentByTypeId(Entity entity, TypeId type) const {
    const auto it = m_pools.find(type);
    return it != m_pools.end() && it->second->has(entity);
}

bool World::removeComponentByTypeId(Entity entity, TypeId type) {
    const auto it = m_pools.find(type);
    if (it == m_pools.end() || !it->second->has(entity)) return false;
    it->second->remove(entity);
    return true;
}

std::vector<Entity> World::entitiesWith(TypeId type) const {
    const auto it = m_pools.find(type);
    return it == m_pools.end() ? std::vector<Entity>{} : it->second->entities();
}

std::vector<TypeId> World::componentTypes() const {
    std::vector<TypeId> types;
    types.reserve(m_pools.size());
    for (const auto& [type, pool] : m_pools) types.push_back(type);
    return types;
}

} // namespace phx
