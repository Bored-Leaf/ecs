#pragma once

#include <print>
#include <cstdint>
#include <limits>
#include <vector>

#include "details/entity.hpp"
#include "entity_handle.hpp"

namespace ecs {
    /**
     * @brief Entity Manager for the ecs.
     *
     * @details Uses a free-list memory management pattern to recycle destroyed entity ID's without allocating new
     * memory.
     * 
     */
    class EntityManager {
    public:

        /** @internal
         * @brief Creates an entity with a free list approach.
         * @details Guarentees the new entity index < kEmpty via a bounds check.
         * 
         * @note If external code has kept an @ref EntityHandle with generation 1 at slot x for long enough that
         * it looped from 1 to max BACK to 1 then the @ref EntityManager will consider this generation valid. To avoid this
         * external code has the ability to specify the index and generation bits in @ref Entity.
         * @note Crahes if the entity capacity of the ecs has been exceeded.
         *
         * @return @ref Entity of the newly created entity
         */
        Entity create() {
        // TODO: Entity Rework
            if (head != kEmpty) {
                EntitySlot& freeSlot{slots[head]};
                EntitySlot::StorageType freeSlotIndex{head};
                head = freeSlot.nextFree();

                freeSlot.setNextFree(kEmpty);
                
                return Entity::make(freeSlotIndex, freeSlot.generation());
            } else {
                if (slots.size() == kEmpty) [[unlikely]] {
                    std::println(stderr, "EntityManager::create(): The number of entities is already at max, cannot create another entity. Max slots is {}.", slots.size());
                    std::abort();
                }
                
                Entity::StorageType entityIndex = slots.size();

                EntitySlot newEntitySlot;
                slots.push_back(newEntitySlot);

                return Entity::make(entityIndex, newEntitySlot.generation());
            }
        }

        /** @internal
         * @brief Destroys an entity.
         * @details Destroys an Entity by bumping the corresponding @ref EnititySlot's generation, using next free approach,
         * setting its nextFree to @ref head, and setting @ref head to @p e's index.
         * Checks if @p e is alive. The max capcity check isn't needed as @ref create() already guarentees @p e's index < kEmpty.
         *
         * @note @ref isAlive already checks if @p e's index is above the current entity slot size.
         * @note Crashes if @ref e is not alive or if @ref e's index is above the current size.
         *
         * @param e Entity to destroy.
         */
        void destroy(const Entity e) {
            if (!isAlive(e)) [[unlikely]] {
                // TODO: Come back to this to clean it up, maybe the log callback functionality can help with this?
                if (e.generation() == 0 ) {
                    std::println(stderr, "EntityManager::destroy(): Passed an Entity with a null generation.");
                } else if (e.index() >= slots.size()) {
                    std::println(stderr, "EntityManager::destroy(): Passed an Entity with an index larger than the current entity size. Passed entity's index {}, entity current capacity {}.", e.index(), slots.size());
                } else { // The original isAlive() check.
                    std::println(stderr, "EntityManager::destroy(): Passed an Entity with a stale generation. Passed entity's generation {}, current generation {}.", e.generation(), slots[e.index()].generation());
                }
                
                std::abort();
            }
            
            slots[e.index()].bumpGeneration();
            slots[e.index()].setNextFree(head);
            head = e.index();
        }

        /** @internal
         * @brief Checks whether an entity is alive or not.
         * @details Compares the handed entity's generation with the corresponding EntitySlot's generation.
         * Checks if @p e's index is above the the current entity slot size.
         * 
         * @param e Entity to compare generation with.
         * @return true if @ref e's generations is the same as the corresponding @ref EntitySlot's generation.
         * @return false if @ref e's generation is not the same as the corresponding @ref EntitySlot's generation.
         */
        [[nodiscard]] bool isAlive(const Entity e) const {
            if (e.index() >= slots.size()) {
                return false;
            }

            return slots[e.index()].generation() == e.generation();
        }

    private:
        // TODO: THE rework.
        /**
         * @brief A struct representing an entity in the ecs.
         * @details Uses the exact same internals and types as @ref Entity as they share the exact same internals
         * but has differntly behaved generation.
         */
        struct EntitySlot {
            using StorageType = Entity::StorageType;
            
            // TODO: If Generation 0 is never met why Generation 0 exists as null?
            // TODO: THE REWORK: How to make generation always 1 and nextFree always kEmpty 
            // with templated rework?
            /** @internal
             * @brief An entity slot that represents entities in the ecs.
             * @details aliases internal types directly from @ref Entity as each types is influenced directly
             * from @ref Entity, such as nextFree referencing the same index constraints as @ref Entity's index by
             * using the same amount of bits, same for generation. This is to ensure no bit-masking corruption can
             * happen when destroying and recycling.
             *
             * @note Defaults to kEmpty for nextFree and 1 for generation.
             */ 
            StorageType nextFreeGeneration{0xFFFF'0001};    ///< @internal Packed values of the EntitySlot's nextFree and generation.

            constexpr static int kNextFreeBits              {Entity::kIndexBits};           ///< @internal How many bits are assigned to the nextFree.
            constexpr static int kGenerationBits            {Entity::kGenerationBits};      ///< @internal How many bits are assigned to the generation.
            constexpr static StorageType kNextFreeMask      {Entity::kIndexMask};           ///< @internal Bitmask for the index bits.
            constexpr static StorageType kGenerationMask    {Entity::kGenerationMask};      ///< @internal Bitmask for the generation bits.

            static_assert(kNextFreeBits + kGenerationBits == std::numeric_limits<StorageType>::digits, "kGenerationBits + kNextFreeBits must be StorageType::digits");
            static_assert(sizeof(StorageType) == sizeof(Entity::StorageType), "EntitySlots must match Entity byte size");
            static_assert(kNextFreeBits == Entity::kIndexBits, "Free-list index bits must match Entity index bits");
            static_assert(kGenerationBits == Entity::kGenerationBits, "EntitySlot Generation bits must match Entity generation bits");

            
             /// @internal @brief Returns the nextFree value from @ref nextFreeGeneration.
            constexpr StorageType nextFree() const { return nextFreeGeneration >> kGenerationBits; }

             /// @internal @brief  Returns the generation value from @ref nextFreeGeneration.
            constexpr StorageType generation() const { return nextFreeGeneration & kGenerationMask; }

            /** @internal
             * @brief Sets nextFree to a new value.
             * 
             * @param newNextFree The value to set @ref nextFreeGeneration's nextFree to.
             */
            constexpr void setNextFree(StorageType newNextFree) {
                nextFreeGeneration = (nextFreeGeneration & ~(kNextFreeMask << kGenerationBits))
                                   | ((newNextFree & kNextFreeMask) << kGenerationBits);
            }

            /// @internal @brief Bumps @ref nextFreeGeneration by one int.
            constexpr void bumpGeneration() {
                StorageType newGen = generation() + 1;
                if ((newGen & kGenerationMask) == 0) {
                    newGen = 1;
                }

                setGeneration(newGen);
            }

        private:
            /** @internal
             * @brief Sets generation to a new value.
             * 
             * @param newGen The value to set @nextFreeGeneration's generation to.
             */
            constexpr void setGeneration(StorageType newGen) {
                nextFreeGeneration = (nextFreeGeneration & ~kGenerationMask)
                                   | (newGen & kGenerationMask);
            }
        };

        std::vector<EntitySlot>         slots{};            ///< @internal Holds @ref EntitySlots
        // TODO: THE rework, Change when updating Entity to templated
        std::uint16_t                   head{kEmpty};       ///< @internal Holds the index of next reusable @ref Entity slot

        // TODO: THE rework, Change when updating Entity to templated
        constexpr static std::uint16_t  kEmpty{std::numeric_limits<std::uint16_t>::max()};  ///< @internal Represents the end of reusable slots
        static_assert(kEmpty == Entity::kIndexMask, "kEmpty must be same bytes size as Entity::kIndexMask");
    };
}