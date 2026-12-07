#pragma once

#include <print>
#include <cassert>
#include <limits>
#include <vector>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <concepts>
#include <type_traits>
#include <span>

#include "details/entity.hpp"
#include "details/sparse_set_base.hpp"

namespace ecs {
    /** @internal
     * @brief A sparse set design for the ecs.
     *
     * @details The first version of this ecs uses a Sparse set data structure.
     * 
     * @tparam T The component of the sparse set.
     */
    template <typename T>
    class SparseSet : public SparseSetBase {
    public:
        /** @internal
         * @brief Checks if an @ref Entity has a component in the sparse set.
         * 
         * @param e The @ref Entity checked to have a component.
         * @return true If the entity has a component.
         * @return false If the sparse array size is smaller than the entities index
         * or if the entity does not have a component.
         */
        bool has(const ecs::Entity e) const {
            if (sparse.size() <= e.index()) {
                return false;
            }

            return sparse[e.index()] != kEmpty;
        }

        /** @internal
         * @brief Gets component data of `e`.
         * @details Gets the component data of an @ref Entity `e`, result is a reference, const if the
         * @ref SparseSet is const.
         * If the result is a reference, component data can be updated in-place.
         *
         * 
         * @note Crashes when an @ref Entity without a component is passed to enforce strict
         * state determinism and prevent unnoticed bugs.
         * @note Recommended to use `T` briefly: get it, use it and drop it within the same piece of code. Never 
         * store `T` long term, store the @ref EntityHandle instead and call @ref get again when you need the data.
         *
         * @warning `T` is only safe to use until the next @ref add, @ref replace, @ref addOrReplace or @ref remove call.
         *
         * @param e The @ref Entity to qurey.
         * @return Reference of the component data of `e`, const when @ref SparseSet is const.
         *
         * @see replace() or addOrReplace() for updating whole components.
         */
        auto& get(this auto& self, const ecs::Entity e) {
            if (!self.has(e)) [[unlikely]] {
                std::println(stderr, "SparseSet<T>::get(): The entity must have a component. Entity Index: {}, Entity Generation: {}.", e.index(), e.generation());
                std::abort();
            }

            std::uint32_t densePosition{self.sparse[e.index()]};
            return self.denseComponents[densePosition];
        }

        /** @internal
         * @brief Gets a non owning view of the components from @ref denseComponents.
         * 
         * @warning The resulting span is only safe to use until the next @ref add, @ref replace, @ref addOrReplace or @ref remove call.
         *
         * @param self 
         * @return A std::span of @ref denseComponents.
         */
        auto getDenseComponents(this auto& self) {
            return std::span{self.denseComponents};
        }

        /** @internal
         * @brief Gets a non owning view of all the @ref Entities from @ref denseEntities.
         *
         * @warning The resulting span is only safe to use until the next @ref add, @ref replace, @ref addOrReplace or @ref remove call.
         * 
         * @return A const std::span of @ref denseEntities.
         */
        std::span<const ecs::Entity> getDenseEntities() const {
            return denseEntities;
        }

        /** @internal
         * @brief Adds an @ref Entity and component if the @ref Entity does have a component.
         *
         * @note Crashes when an `e` already has a component to enforce strict state 
         * determinism and prevent unnoticed bugs.
         * 
         * @tparam U Component to add, same as `T`.
         * @param e The @ref Entity to add a component to.
         * @param component The component to add for `e`.
         */
        template <typename U>
            requires std::same_as<std::remove_cvref_t<U>, T>
        void add(const ecs::Entity e, U&& component) {
            if (has(e)) [[unlikely]] {
                // TODO: Use log callback for all print message for custom logging
                std::println(stderr, "sparseSet<T>::add(): The entity must not already contain a component. Entity Index: {}, Entity Generation: {}.", e.index(), e.generation());
                std::abort();
            }
            
            if (sparse.size() <= e.index()) {
                sparse.resize(e.index() + 1, kEmpty);
            }

            std::uint32_t sparseIndex{static_cast<std::uint32_t>(denseEntities.size())};

            denseEntities.push_back(e);
            denseComponents.push_back(std::forward<U>(component));

            sparse[e.index()] = sparseIndex;
        }

        /** @internal
         * @brief Replaces component data of an @ref Entity if `e` already has a component.
         *
         * @note Crashes when an `e` doesn't have a component to enforce strict state
         * determinism and prevent unnoticed bugs.
         *
         * @tparam U Component to replace, same as `T`.
         * @param e The @ref Entity whose component to replace.
         * @param component The component to replace for `e`.
         *
         * @see get() for updating one or two fields of a component.
         */
        template <typename U>
            requires std::same_as<std::remove_cvref_t<U>, T>
        void replace(const ecs::Entity e, U&& component) {
            if (!has(e)) [[unlikely]] {
                std::println(stderr, "SparseSet<T>::replace(): The entity must have a component to replace. Entity Index: {}, Entity Generation: {}.", e.index(), e.generation());
                std::abort();
            }

            get(e) = std::forward<U>(component);
        }

        /** @internal
         * @brief Adds or replaces an @ref Entity and its component data, whether the Entity or component
         * data already exists or not.
         * @details Inteded to be the "lazy" way of adding a component to an entity with slightly more overhead
         * than @ref add() and @ref replace().
         * 
         * @tparam U component to add or relace, same as 'T'.
         * @param e The @ref Entity to add a component to or replace.
         * @param component The component to add or replace for `e`.
         *
         * @see get() for updating individual fields of a component.
         */
        template <typename U>
            requires std::same_as<std::remove_cvref_t<U>, T>
        void addOrReplace(const ecs::Entity e, U&& component) {
            if (has(e)) {
                replace(e, std::forward<U>(component));
            } else {
                add(e, std::forward<U>(component));
            }
        }

        /** @internal
         * @brief Removes an @ref Entity and its components if the @ref Entity has a component.
         *
         * @note Crashes when an @ref Entity without a component is passed to enforce strict
         * state determinism and prevent unnoticed bugs.
         * 
         * @param e The @ref Entity to remove.
         */
        void remove(const ecs::Entity e) {
            if (!has(e)) [[unlikely]] {
                std::println(stderr, "sparseSet<T>::remove(): The entity must have a component. Entity Index: {}, Entity Generation: {}.", e.index(), e.generation());
                std::abort();
            }

            std::uint32_t densePosition{sparse[e.index()]};

            denseEntities[densePosition] = std::move(denseEntities.back());
            std::uint32_t swappedEntityDensePosition{denseEntities[densePosition].index()};
            sparse[swappedEntityDensePosition] = densePosition;
            denseEntities.pop_back();

            if (densePosition != denseComponents.size() - 1) {
                denseComponents[densePosition] = std::move(denseComponents.back());
            }
            denseComponents.pop_back();

            sparse[e.index()] = kEmpty;
        }

        /** @internal
         * @brief Removes an @ref Entity and its components only if e is present, otherwise nothing happens.
         * 
         * @param e The @ref Entity to remove.
         */
        void removeIfPresent(const ecs::Entity e) override {
            if (has(e)) {
                remove(e);
            }
        }

    private:
        std::vector<std::uint32_t>          sparse;             ///< @internal The sparse array to hold entities.
        std::vector<T>                      denseComponents;    ///< @internal The dense array to hold components.
        std::vector<ecs::Entity>            denseEntities;      ///< @internal The dense array to hold @ref Entity.

        constexpr static std::uint32_t      kEmpty{std::numeric_limits<std::uint32_t>::max()};  ///< @internal Represents an empty slot in the sparse array.
        static_assert(kEmpty > Entity::kIndexMask, "Positions are at most Entity::kIndexMask, kEmpty must be larger than Entity::kIndexMask");
    };
}