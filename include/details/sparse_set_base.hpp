#pragma once

#include <span>

#include "details/entity.hpp"

class SparseSetBase {
public:
    virtual void removeIfPresent(const ecs::Entity e) = 0;

    virtual ~SparseSetBase() = default;
};