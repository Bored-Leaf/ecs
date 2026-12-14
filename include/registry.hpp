#pragma once

#include <unordered_map>
#include <typeindex>
#include <memory>

#include <print>

#include "details/entity.hpp"
#include "details/sparse_set_base.hpp"
#include "details/sparse_set.hpp"

// TODO: Set of functions that implicitly add sparse sets and another set of explicitly adding sparse sets.

namespace ecs {
    // TODO: THE rework.
    /**
     * @brief Public API for the ecs.
     * 
     */
    class Registry {
    public:
        /**
         * @brief Adds an @ref Entity to a sparse set.
         * 
         * @tparam T 
         * @param e 
         * @param component 
         */
        template<typename T>
        void add(const ecs::Entity e, T& component) {
            // TODO: Perfect forwarding. std::source_location or something
            SparseSet<T>& pool{getAndCreatePool<T>()};
            pool.add(e, component);
        }

        /**
         * @brief 
         * 
         * @tparam T 
         */
        template<typename T>
        void get() {
            SparseSet<T>& pool{getPool()};
        }
    
    private:/**
     * @brief Gets or creates a sparseset. Implicitly adds pools if they do not alread exist.
     * 
     * @tparam T 
     * @param component 
     * @return SparseSetBase& 
     */
        template<typename T>
        SparseSet<T>& getAndCreatePool() {
            // TODO: Don't use typeid so can use -fno-rtti flag
            std::type_index componentType{std::type_index(typeid(T))};
            
            
            if (auto it = sparsePools.find(componentType); it != sparsePools.end()) {
                return static_cast<SparseSet<T>&>(*it->second);
            }

            auto [it, inserted] = sparsePools.try_emplace(
                componentType,
                std::make_unique<SparseSet<T>>()
            );

            return static_cast<SparseSet<T>&>(*it->second);
        }

        SparseSetBase& getPool() {
            // doesn't make a pool if it doesn't exist.
        }

        std::unordered_map<std::type_index, std::unique_ptr<SparseSetBase>> sparsePools;
    };
}