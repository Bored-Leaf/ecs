#pragma once

#include <unordered_map>
#include <typeindex>
#include <memory>

#include <print>

#include "details/entity.hpp"
#include "details/sparse_set_base.hpp"
#include "details/sparse_set.hpp"

namespace ecs {
    /**
     * @brief Public API for the ecs.
     * 
     */
    class Registry {
    public:
        /**
         * @brief 
         * 
         * @tparam T 
         * @param e 
         * @param component 
         */
        template<typename T>
        void add(const ecs::Entity e, const T& component) {
            
            SparseSetBase& pool{getAndCreatePool(component)};
        }

        /**
         * @brief 
         * 
         * @tparam T 
         */
        template<typename T>
        void get() {
            SparseSetBase& pool{getPool()};
        }
    
    private:/**
     * @brief Implicitly adds pools if they do not alread exist.
     * 
     * @tparam T 
     * @param component 
     * @return SparseSetBase& 
     */
        template<typename T>
        SparseSetBase& getAndCreatePool(const T& component) {
            std::type_index componentType{std::type_index(typeid(T))};
            auto poolIT = sparsePools.find(componentType);

            if (poolIT == sparsePools.end()) {
                std::println("Pool must be created");
                sparsePools[componentType] = std::make_unique<SparseSet<T>>();
                poolIT = sparsePools.find(componentType);
                return *poolIT->second;
            }

            std::println("Pool already created");
            return *poolIT->second;
        }

        SparseSetBase& getPool() {
            // doesn't make a pool if it doesn't exist.
        }

        std::unordered_map<std::type_index, std::unique_ptr<SparseSetBase>> sparsePools;
    };
}