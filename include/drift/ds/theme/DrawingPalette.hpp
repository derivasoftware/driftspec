#ifndef DRIFTSPEC_THEME_DRAWINGPALETTE_HPP
#define DRIFTSPEC_THEME_DRAWINGPALETTE_HPP

#include <map>
#include <string>
#include <vector>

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
  /// Each drawing token, light and dark (DS-393).
  static std::vector<drift::core::theme::Token> drawingTokens();
  /// Each page's tokens, light and dark: the viewer's, the night viewer's, the live session's, the playground's and
  /// the design page's.
  static std::map<std::string, std::vector<drift::core::theme::Token>> pageTokens();
  /// A colour `share` of the way from `under` to `over`, as CSS's color-mix(in srgb, over share%, under) gives it.
  static std::string mixed(const std::string& over, const std::string& under, double share);
  /// A drawing looks as the playground draws it (DS-490): each of its tokens the playground's colour its rules give it.
  static void drawnAsThePlayground(std::vector<drift::core::theme::Token>& out_tokens,
                                   const std::map<std::string, std::vector<drift::core::theme::Token>>& pages);
  /// The viewer looks as the playground (DS-495): each of its tokens the playground's colour for the same role.
  static void viewedAsThePlayground(std::map<std::string, std::vector<drift::core::theme::Token>>& out_pages);

  drift::core::theme::Palette palette_;
};

}  // namespace theme
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_THEME_DRAWINGPALETTE_HPP
