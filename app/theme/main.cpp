// ds_theme: what one writer of the theme writes (DS-393). Built from the theme's sources alone and never shipped; the
// pages carry what it writes between their theme markers, and tools/theme.py checks or rewrites them with it. Since
// DS-647 the writers are driftcore's, filled with driftspec's palette.
//   ds_theme <form>     svg, sequence, playground, design-page (the viewer's pages are driftcore's, DS-1186)
#include <iostream>
#include <string>

#include "drift/core/theme/Theme.hpp"
#include "drift/core/theme/Writers.hpp"
#include "drift/ds/theme/DrawingPalette.hpp"

int main(int argc, char** argv) {
  const drift::ds::theme::DrawingPalette palette;
  const drift::core::theme::Theme theme(palette.palette());
  const auto writers = drift::core::theme::ThemeWriterFactory::of(theme);
  if (argc != 2 || !writers.count(argv[1])) {
    std::cerr << "usage: ds_theme <form>; the forms:";
    for (const auto& w : writers) std::cerr << " " << w.first;
    std::cerr << "\n";
    return 2;
  }
  std::cout << writers.at(argv[1])->write(theme);
  return 0;
}
