#include "drift/ds/api/LineStep.hpp"

#include <algorithm>
#include <utility>

#include "drift/core/emit/SinkFactory.hpp"

namespace drift {
namespace ds {
namespace api {

namespace {

const std::vector<std::string> kOrder = {"added", "changed", "renamed", "revised", "merged", "moved", "removed"};

std::size_t rankOf(const std::string& mark) {
  const auto at = std::find(kOrder.begin(), kOrder.end(), mark);
  return static_cast<std::size_t>(at - kOrder.begin());
}

// a field that lists (an enum's values, written comma-separated): three commas at least on one side
bool lists(const std::string& text) {
  std::size_t commas = 0;
  for (std::size_t at = text.find(", "); at != std::string::npos; at = text.find(", ", at + 2)) ++commas;
  return commas >= 3;
}

std::vector<std::string> itemsOf(const std::string& text) {
  std::vector<std::string> out;
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find(',', start);
    if (end == std::string::npos) end = text.size();
    std::string item = text.substr(start, end - start);
    item.erase(0, item.find_first_not_of(' '));
    item.erase(item.find_last_not_of(' ') + 1);
    if (!item.empty()) out.push_back(item);
    start = end + 1;
  }
  return out;
}

}  // namespace

LineStep::LineStep(const model::Metamodel& metamodel, const Workspace& before, const Workspace& after,
                   const drift::core::viewer::DeltaOverlay& overlay, const std::vector<std::string>& boxKinds)
    : metamodel_(metamodel), before_(before), after_(after), overlay_(overlay), boxKinds_(boxKinds.begin(), boxKinds.end()) {
  // a box is a card the drawing holds rows in: not a package or a module, which hold boxes
  boxKinds_.erase("package");
  boxKinds_.erase("module");
  entitiesBefore_ = before_.model().entities().size();
  entitiesAfter_ = after_.model().entities().size();
  for (const auto& mark : overlay_.marks()) {
    ++counts_[mark.mark];
    const std::string code = codeOf(mark);
    const std::string beforeKey = mark.was.empty() ? mark.key : mark.was.front();
    std::vector<std::pair<std::string, std::pair<const model::Model*, std::string>>> places;
    if (mark.mark != "added") places.push_back({"before", {&before_.model(), beforeKey}});
    if (mark.mark != "removed") places.push_back({"after", {&after_.model(), mark.key}});
    for (const auto& [side, at] : places) {
      const std::string box = boxOf(*at.first, at.second);
      if (box.empty()) continue;
      Touched& touched = sides_[side][box];
      if (box == at.second) {
        touched.box = code;
      } else if (const model::Entity* e = at.first->find(at.second)) {
        touched.rows[e->name] = code;
      }
    }
  }
  for (const char* side : {"before", "after"}) {
    std::vector<std::pair<std::size_t, std::string>> ranked;  // the most touched first: a box marked counts three rows
    for (const auto& [box, touched] : sides_[side]) ranked.push_back({touched.rows.size() + (touched.box.empty() ? 0 : 3), box});
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<std::string>& shown = shown_[side];
    for (const auto& r : ranked) {
      if (shown.size() == kDrawn) break;
      shown.push_back(r.second);
    }
    drawn_[side] = (std::string(side) == "before" ? before_ : after_).drawnBoxes(shown, kWidth);
  }
}

std::string LineStep::boxOf(const model::Model& model, const std::string& key) const {
  std::string at = key;
  for (int depth = 0; depth < 32 && !at.empty(); ++depth) {
    const model::Entity* e = model.find(at);
    if (!e) return "";
    if (boxKinds_.count(metamodel_.nameOf(e->kind))) return at;
    at = e->scope;
  }
  return "";
}

std::string LineStep::valueOf(const model::Model& model, const std::string& key, const std::string& field, bool& out_found) const {
  const model::Entity* e = model.find(key);
  out_found = e != nullptr;
  if (!e) return "";
  if (field == "parent") return e->scope;
  if (field == "kind") return metamodel_.nameOf(e->kind);
  if (field == "@name" || field == "name") return e->name;
  if (field == "@flags") {
    std::string flags;
    for (const auto& flag : e->flags) flags += (flags.empty() ? "" : ",") + flag;
    return flags;
  }
  const auto found = e->fields.find(field);
  out_found = found != e->fields.end();
  return out_found ? found->second : "";
}

std::string LineStep::codeOf(const drift::core::viewer::Mark& mark) {
  static const std::map<std::string, std::string> codes = {{"added", "a"},  {"changed", "c"}, {"renamed", "n"}, {"revised", "v"},
                                                           {"merged", "x"}, {"moved", "m"},   {"removed", "r"}};
  const auto found = codes.find(mark.mark);
  return (found == codes.end() ? "c" : found->second) + (mark.proposed ? "?" : "");
}

void LineStep::item(const drift::core::viewer::Mark& mark, drift::core::emit::ISink& sink) const {
  const std::string beforeKey = mark.was.empty() ? mark.key : mark.was.front();
  sink.beginRecord();  // fields in byte order
  sink.field("change").value(mark.mark);
  if (!mark.fields.empty()) {
    sink.field("fields").beginRecord();
    std::vector<std::string> names = mark.fields;
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
      bool wasThere = false, isThere = false;
      const std::string was = valueOf(before_.model(), beforeKey, name, wasThere);
      const std::string is = valueOf(after_.model(), mark.key, name, isThere);
      sink.field(name);
      if (lists(was) || lists(is)) {  // a list as what it gained and lost, and how many it holds
        const std::vector<std::string> a = itemsOf(was), b = itemsOf(is);
        sink.beginRecord();
        sink.field("minus").beginList();
        for (const auto& x : a)
          if (std::find(b.begin(), b.end(), x) == b.end()) sink.value(x);
        sink.endList();
        sink.field("of").integer(static_cast<std::int64_t>(b.size()));
        sink.field("plus").beginList();
        for (const auto& x : b)
          if (std::find(a.begin(), a.end(), x) == a.end()) sink.value(x);
        sink.endList();
        sink.endRecord();
      } else {
        sink.beginList();
        wasThere ? sink.value(was) : sink.null();
        isThere ? sink.value(is) : sink.null();
        sink.endList();
      }
    }
    sink.endRecord();
  }
  sink.field("key").value(mark.key);
  sink.field("kind").value(mark.kind);
  sink.field("perspective").value(mark.perspective);
  if (mark.proposed) sink.field("proposed").boolean(true);
  if (!mark.was.empty()) {
    sink.field("was").beginList();
    for (const auto& w : mark.was) sink.value(w);
    sink.endList();
  }
  sink.endRecord();
}

void LineStep::side(const std::string& name, drift::core::emit::ISink& sink) const {
  const auto touched = sides_.find(name);
  const auto shown = shown_.find(name);
  sink.beginRecord();
  sink.field("marks").beginRecord();
  std::vector<std::string> boxes = shown == shown_.end() ? std::vector<std::string>() : shown->second;
  std::sort(boxes.begin(), boxes.end());
  for (const std::string& box : boxes) {
    const Touched& t = touched->second.at(box);
    sink.field(box).beginRecord();
    sink.field("box");
    t.box.empty() ? sink.null() : sink.value(t.box);
    sink.field("rows").beginRecord();
    for (const auto& [row, code] : t.rows) sink.field(row).value(code);
    sink.endRecord();
    sink.endRecord();
  }
  sink.endRecord();
  const std::string& svg = drawn_.at(name);
  sink.field("svg");
  svg.empty() ? sink.null() : sink.value(svg);
  sink.field("total").integer(touched == sides_.end() ? 0 : static_cast<std::int64_t>(touched->second.size()));
  sink.endRecord();
}

std::string LineStep::json(const Tick& tick) const {
  std::vector<const drift::core::viewer::Mark*> marks;
  for (const auto& mark : overlay_.marks()) marks.push_back(&mark);
  std::stable_sort(marks.begin(), marks.end(), [](const auto* a, const auto* b) {
    return std::make_pair(rankOf(a->mark), a->key) < std::make_pair(rankOf(b->mark), b->key);
  });
  const auto sink = drift::core::emit::SinkFactory::json(false);
  sink->beginRecord();  // fields in byte order
  sink->field("about").value(tick.about);
  sink->field("author").value(tick.author);
  sink->field("counts").beginRecord();
  for (const auto& [mark, count] : counts_) sink->field(mark).integer(count);
  sink->endRecord();
  sink->field("date").value(tick.date);
  sink->field("drawn").beginRecord();
  sink->field("after");
  side("after", *sink);
  sink->field("before");
  side("before", *sink);
  sink->endRecord();
  sink->field("entities")
      .beginList()
      .integer(static_cast<std::int64_t>(entitiesBefore_))
      .integer(static_cast<std::int64_t>(entitiesAfter_))
      .endList();
  sink->field("items").beginList();
  for (std::size_t i = 0; i < marks.size() && i < kListed; ++i) item(*marks[i], *sink);
  sink->endList();
  sink->field("more").integer(marks.size() > kListed ? static_cast<std::int64_t>(marks.size() - kListed) : 0);
  sink->field("mr").integer(tick.mr);
  sink->field("overlay");
  overlay_.emit(*sink);
  sink->field("revision").value(tick.revision);
  sink->field("title").value(tick.title);
  sink->endRecord();
  return sink->result();
}

}  // namespace api
}  // namespace ds
}  // namespace drift
