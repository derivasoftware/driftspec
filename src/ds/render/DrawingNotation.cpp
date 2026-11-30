#include "drift/ds/render/DrawingNotation.hpp"

namespace drift {
namespace ds {
namespace render {

// DriftSpec's words as IrNode::badgeOf, Layout and Svg name them in code today (LEAKS L4 to L7)
DrawingNotation::DrawingNotation() {
  using N = drift::core::render::Notation;
  notation_.badge("class", "C").badge("interface", "I").badge("enum", "E").badge("dataclass", "D").badge("function", "f");
  notation_.badge("struct", "S").badge("requirement", "R").badge("constraint", "K").badge("verification", "V");
  notation_.badge("namespace", "M");  // a module, as the design names it: never C++'s namespace (DS-676)
  notation_.plainBadge("C", "A");     // a class names no classifier; an abstract one is A
  notation_.shape("box", N::Shape::box).shape("container", N::Shape::container).shape("note", N::Shape::note);
  notation_.shape("initial", N::Shape::start).shape("final", N::Shape::end).shape("state", N::Shape::capsule);
  notation_.shape("lifeline", N::Shape::lane);
  notation_.edge("inheritance", {N::Tip::triangle, N::Tip::triangle, false, true, false});
  notation_.edge("realization", {N::Tip::triangle, N::Tip::triangle, true, true, false});
  notation_.edge("composition", {N::Tip::diamondFilled, N::Tip::diamondFilled, false, false, true});
  notation_.edge("aggregation", {N::Tip::diamond, N::Tip::diamond, false, false, true});
  notation_.edge("dependency", {N::Tip::arrow, N::Tip::arrow, true, false, false});
  notation_.edge("association", {N::Tip::arrow, N::Tip::arrow, false, false, false});
  notation_.edge("call", {N::Tip::arrow, N::Tip::arrow, false, false, false});  // a caller over what it calls (DS-674)
  notation_.edge("frame", {N::Tip::arrow, N::Tip::arrow, false, true, false});  // a frame under the one it calls (DS-677)
  notation_.edge("attachment", {N::Tip::none, N::Tip::none, true, false, false});
  notation_.actor("actor").members("attributes").members("methods").curved("state");
}

}  // namespace render
}  // namespace ds
}  // namespace drift
