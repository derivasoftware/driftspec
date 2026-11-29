#ifndef DRIFTSPEC_RENDER_LOOK_HPP
#define DRIFTSPEC_RENDER_LOOK_HPP

#include "drift/core/render/Notation.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/render/DrawingNotation.hpp"
#include "drift/ds/theme/DrawingPalette.hpp"

namespace drift {
namespace ds {
namespace render {

/// How driftspec draws (DS-647): its palette as driftcore's theme and its notation, what driftcore's renderer reads,
/// built once where a door starts and handed on by const&.
class Look {
 public:
  Look() : theme_(palette_.palette()) {}
  Look(const Look&) = delete;  // the drawings made on it hold its theme and notation by reference
  const drift::core::theme::Theme& theme() const { return theme_; }
  const drift::core::render::Notation& notation() const { return notation_.notation(); }

 private:
  const theme::DrawingPalette palette_;
  const drift::core::theme::Theme theme_;
  const DrawingNotation notation_;
};

}  // namespace render
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_RENDER_LOOK_HPP
