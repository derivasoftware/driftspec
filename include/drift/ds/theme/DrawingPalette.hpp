#ifndef DRIFTSPEC_THEME_DRAWINGPALETTE_HPP
#define DRIFTSPEC_THEME_DRAWINGPALETTE_HPP

#include "drift/core/theme/Palette.hpp"

namespace drift {
namespace ds {
namespace theme {

/// What DriftSpec brings to driftcore's theme (driftcore L8, DS-613): its drawing tokens and its pages' tokens, as
/// the playground dresses them (DS-490, DS-495), the stylesheet its drawings carry with a rule per kind, the
/// stylesheets of its five pages (viewer, night viewer, live page, playground, design page) and each kind's badge in a
/// terminal. Built once by whoever draws and handed on by const reference. driftcore's theme handed it writes what
/// ds::theme writes today, form for form; driftcore's tests keep a copy of it as their DriftSpec fixture.
class DrawingPalette {
 public:
  DrawingPalette();
  const drift::core::theme::Palette& palette() const { return palette_; }

 private:
  /// ds's theme as driftcore's palette: its values and where each goes, the one source of DriftSpec's look.
  static drift::core::theme::Palette made();

  drift::core::theme::Palette palette_;
};

}  // namespace theme
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_THEME_DRAWINGPALETTE_HPP
