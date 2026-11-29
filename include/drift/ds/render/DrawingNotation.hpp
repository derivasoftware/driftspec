#ifndef DRIFTSPEC_RENDER_DRAWINGNOTATION_HPP
#define DRIFTSPEC_RENDER_DRAWINGNOTATION_HPP

#include "drift/core/render/Notation.hpp"

namespace drift {
namespace ds {
namespace render {

/// How driftcore draws DriftSpec's words (driftcore L4 to L7, DS-613): the badge of each classifier (class C, interface
/// I, ... verification V; a class that names none C, an abstract one A), the shape of each node kind the IR writes,
/// how each edge kind is drawn, the actor, the sections that hold members and the state diagram's curves. Built once by
/// whoever draws and handed on by const reference; driftcore's tests keep a copy of it as their DriftSpec fixture.
class DrawingNotation {
 public:
  DrawingNotation();
  const drift::core::render::Notation& notation() const { return notation_; }

 private:
  drift::core::render::Notation notation_;
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_DRAWINGNOTATION_HPP
