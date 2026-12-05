#pragma once

#include <cstdint>

namespace ecs {

    /**
     * @brief A public facing Entity Handle to be handed back into the ecs.
     */
     // TODO: THE rework, Figure out how to sync with Entity without including because of the circular dependency.
     // Maybe change Entity::toHandle to a Registry::toEntity and Registry::toHandle.
    struct EntityHandle {
        std::uint32_t indexGeneration{};    ///< Packed values of the EntityHandle's index and generation.

        /**
         * @brief Compares two entities for equality of their indexGeneration.
         * 
         * @param h The EntityHandle to compare to.
         * @return true if h.indexGeneration equals indexGeneration.
         * @return false if h.indexGeneration does not equal indexGeneration.
         */
        constexpr bool operator==(const EntityHandle& h) const {
            return h.indexGeneration == indexGeneration;
        }
    };
}