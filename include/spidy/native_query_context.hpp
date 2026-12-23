#pragma once
#include "swing.hpp"
#include <cstdint>

namespace spidy::native_rays {
// Available only during the verified native collision callback. Never retain
// this object, its world, or its transient filter context beyond that callback.
class QueryContext : public WorldQueries {
  public:
    virtual uint64_t identity() const = 0;
    virtual uint32_t error() const = 0;
};
using Visitor = void (*)(const QueryContext&);
// Which actors (by their handle) a body that moves may belong to and be a
// vehicle: held on to and stopped at like a wall. None before it is set.
using VehicleTest = bool (*)(uint32_t handle);
void setVehicles(VehicleTest);
// Whether a hand stops at that actor's body (rays of HandCollision's tags).
void setSolids(VehicleTest);
void setVisitor(Visitor);
} // namespace spidy::native_rays
