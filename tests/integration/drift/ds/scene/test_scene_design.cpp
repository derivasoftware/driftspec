// @verifies VER-00076-1
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/core/viewer/ViewerPage.hpp"
#include "drift/core/viewer/ViewerPalette.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The scene of ds's own design (REQ-00069-2): every box of the model has one place, as the core places it from the
/// scene's measures (DS-1348), inside its parent, apart from its siblings, with and without private members.
class TestSceneOfTheDesign : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::vector<drift::core::scene::Node> nodes;
  std::map<std::string, const drift::core::scene::Node*> byId;
  drift::core::scene::PlacedScene full;  ///< the core's boxes, every member drawn, by node index
  drift::core::scene::PlacedScene lean;  ///< private members hidden, following them

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    const drift::core::scene::SceneDocument doc = drift::ds::scene::Scene(model, metamodel).build();
    nodes = doc.nodes;
    for (const auto& n : nodes) byId[n.id] = &n;
    const drift::core::scene::Placer placer(doc, doc.placement);
    full = placer.place({});
    lean = placer.place({{"*", "hide-private", "yes"}}, &full.widths);
  }

  static bool inside(const drift::core::layout::Box& in, const drift::core::layout::Box& out) {
    const double e = 0.01;
    return in.x >= out.x - e && in.y >= out.y - e && in.x + in.w <= out.x + out.w + e && in.y + in.h <= out.y + out.h + e;
  }
  static bool apart(const drift::core::layout::Box& a, const drift::core::layout::Box& b) {
    return a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
  }

  void nestsAndKeepsApart(bool hidden) {
    const drift::core::scene::PlacedScene& placed = hidden ? lean : full;
    std::map<std::string, std::size_t> at;
    for (std::size_t i = 0; i < nodes.size(); ++i) at[nodes[i].id] = i;
    std::map<std::string, std::vector<std::size_t>> siblings;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
      const auto& n = nodes[i];
      if (!placed.shown[i]) continue;
      if (!n.parent.empty() && n.kind != "interface") {  // an interface sits on its package's border, as a port
        EXPECT_TRUE(inside(placed.boxes[i], placed.boxes[at.at(n.parent)])) << n.id << (hidden ? " (lean)" : "");
      }
      siblings[n.parent].push_back(i);
    }
    for (const auto& s : siblings) {
      for (size_t i = 0; i < s.second.size(); ++i)
        for (size_t j = i + 1; j < s.second.size(); ++j) {
          const std::size_t a = s.second[i], b = s.second[j];
          EXPECT_TRUE(apart(placed.boxes[a], placed.boxes[b])) << nodes[a].id << " and " << nodes[b].id;
        }
    }
  }

  static std::string packOf(const std::string& page, const std::string& mark = "const PACKED='") {
    const auto found = page.find(mark);
    if (found == std::string::npos) return "";
    const auto at = found + mark.size();
    return page.substr(at, page.find('\'', at) - at);
  }

  static std::string packedIn(const std::string& page) { return drift::core::format::common::Packing::unpack(packOf(page)); }
};

TEST_F(TestSceneOfTheDesign, EveryClassFunctionAndMemberOfTheModelHasAPlace) {
  int units = 0, rows = 0;
  for (const auto& pair : model.entities()) {
    const auto& e = pair.second;
    if (e.expected) continue;
    if (e.kind == drift::ds::model::Kind::Class || e.kind == drift::ds::model::Kind::Function || e.kind == drift::ds::model::Kind::Enum) {
      ++units;
      EXPECT_EQ(byId.count(e.id), 1u) << e.id;
    }
    if (e.kind == drift::ds::model::Kind::Method || e.kind == drift::ds::model::Kind::Attribute) {
      ++rows;
      EXPECT_EQ(byId.count(e.id), 1u) << e.id;
    }
  }
  EXPECT_GT(units, 60);
  EXPECT_GT(rows, 200);
}

// @verifies VER-00077-1
// @verifies VER-00084-9
TEST_F(TestSceneOfTheDesign, ThePageOfTheDesignCarriesEveryNodeAndNothingClosesItsScript) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::string page = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                               .write(drift::ds::scene::Scene(model, metamodel).build(), {"design"}, sink);
  const std::string scene = packedIn(page);
  for (const auto& n : nodes) EXPECT_NE(scene.find("\"" + n.id + "\""), std::string::npos) << n.id;
  EXPECT_EQ(page.find("</script>"), page.rfind("</script>"));  // the scene inside never ends the viewer's script
  // REQ-00075-9: what the tool adds to a scene is bounded, the scene grows with the design it draws; the core's placer
  // travels packed beside the scene, a resource of its own, bounded on its own and not counted as the tool's (DS-1351);
  // the tool's own, 120 KiB since driftcore v0.3.17 grew the viewer (DS-1356)
  const std::string placer = packOf(page, "const PLACER='");
  EXPECT_FALSE(placer.empty());
  EXPECT_LT(page.size() - packOf(page).size() - placer.size(), 120u * 1024u);
  EXPECT_LT(placer.size(), 96u * 1024u);
  EXPECT_LT(packOf(page).size(), 128u * nodes.size());  // each node with its relations, artefacts and behaviours
}

// @verifies VER-00078-2
// @verifies VER-00084-9
TEST_F(TestSceneOfTheDesign, TheDesignEmbedsAsOneFrameCarryingTheWholePage) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::string page = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                               .write(drift::ds::scene::Scene(model, metamodel).build(), {"design"}, sink);
  const std::string frame = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                                .write(drift::ds::scene::Scene(model, metamodel).build(), {"design", "", {}, true, 500}, sink);
  EXPECT_EQ(frame.rfind("<iframe ", 0), 0u);
  EXPECT_NE(frame.find("height:500px"), std::string::npos);
  EXPECT_EQ(frame.find('<', 1), frame.rfind("</iframe>"));  // the page travels escaped: no tag of it opens inside the host
  EXPECT_NE(frame.find("&lt;canvas"), std::string::npos);
  const std::string scene = packedIn(frame);  // base64 needs no escaping in an attribute: the pack travels as it is
  for (const auto& n : nodes) EXPECT_NE(scene.find("\"" + n.id + "\""), std::string::npos) << n.id;
  EXPECT_LT(frame.size(), page.size() + 16u * 1024u);  // escaped for the attribute, the page grows little
}

// @verifies VER-00101-2
TEST_F(TestSceneOfTheDesign, AnEmbeddingPageSteersTheViewerAndHearsTheReader) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::string page = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                               .write(drift::ds::scene::Scene(model, metamodel).build(), {"design"}, sink);
  const auto at = page.find("const VIEWER='") + std::string("const VIEWER='").size();
  const std::string viewer = drift::core::format::common::Packing::unpack(page.substr(at, page.find('\'', at) - at));
  EXPECT_NE(viewer.find("window.DS_VIEW="), std::string::npos);
  for (const char* member :
       {"setCam(", "select(id)", "show(id)", "frameAny(", "mark(ids)", "highlight(list)", "notes(list)", "isolate(ids)"})
    EXPECT_NE(viewer.find(member), std::string::npos) << member;
  EXPECT_NE(viewer.find("{ds:'ready'}"), std::string::npos);                                    // when a page can steer it
  EXPECT_NE(viewer.find("{ds:'select',id:"), std::string::npos);                                // what the reader selects
  EXPECT_NE(viewer.find("parent.postMessage({ds:'fullscreen'}"), std::string::npos);            // the page goes fullscreen whole (DS-141)
  EXPECT_NE(viewer.find("parent.postMessage({ds:'note',ids,act:h.act}"), std::string::npos);    // a note folded, opened or seen (DS-102)
  EXPECT_NE(viewer.find("parent.postMessage({ds:'isolate',ids:[...ISO]}"), std::string::npos);  // what the reader isolates (DS-139)
  EXPECT_NE(page.find("id=\"iso\""), std::string::npos);                                        // the isolate button, in the toolbar
}

// @verifies VER-00078-2
// @verifies VER-00084-9
TEST_F(TestSceneOfTheDesign, AReadersStylesheetLandsAfterTheViewersAndCannotCloseIt) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::string page = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                               .write(drift::ds::scene::Scene(model, metamodel).build(),
                                      {"design", ":root{--hue-1:#e06c75}</style><script>bad()</script>"}, sink);
  const auto theme = page.find("--hue-1:#e06c75");
  ASSERT_NE(theme, std::string::npos);
  // the viewer's own styles travel packed and go in before the theme, which wins
  const auto at = page.find("const STYLE='") + std::string("const STYLE='").size();
  // the viewer's own colour of ds's classes, as its theme writes it (DS-393): the viewer's colours are driftcore's
  // (DS-1186), the series ds's layer gives its kinds (DS-1337)
  std::string own;
  const auto pages = drift::core::viewer::ViewerPalette::pages();  // held: the map pages() returns is a temporary
  for (const auto& t : pages.at("viewer"))
    if (t.name == "hue-1") own = "--hue-1:" + t.light;
  ASSERT_FALSE(own.empty());
  EXPECT_NE(drift::core::format::common::Packing::unpack(page.substr(at, page.find('\'', at) - at)).find(own), std::string::npos);
  EXPECT_NE(page.find("insertBefore(st,document.getElementById('theme'))"), std::string::npos);
  EXPECT_LT(page.find("<style id=\"theme\">"), theme);
  EXPECT_NE(page.find("<\\/style><script>bad()"), std::string::npos);  // left as text inside the style, never a tag
  EXPECT_EQ(page.find("</style>", theme), page.find("</style>\n</head>"));
}

// @verifies VER-00080-2
TEST_F(TestSceneOfTheDesign, EveryLinkJoinsTwoNodesOfTheSceneInOneOfTheKindsItDraws) {
  const auto doc = drift::ds::scene::Scene(model, metamodel).build();
  const std::set<std::string> kinds{"inherits", "realises", "owns", "shares", "refs", "uses", "consumes", "calls"};
  bool checkerCallsModel = false;  // the step that types behaviour calls the model (DS-138)
  for (const auto& l : doc.links) {
    EXPECT_EQ(byId.count(l.from), 1u) << l.from;
    EXPECT_EQ(byId.count(l.to), 1u) << l.to;
    EXPECT_TRUE(kinds.count(l.kind)) << l.kind;
    EXPECT_GT(l.count, 0);
    if (l.kind == "calls" && l.from.rfind("driftspec@drift@ds::check::BehaviourTyping::", 0) == 0 &&
        l.to.rfind("driftspec@drift@ds::model::Model::", 0) == 0) {
      checkerCallsModel = true;
      EXPECT_FALSE(l.sequences.empty());
    }
  }
  EXPECT_TRUE(checkerCallsModel);
  EXPECT_GT(doc.links.size(), 200u);
}

// @verifies VER-00080-2
TEST_F(TestSceneOfTheDesign, EveryDiagramListsTheNodesItShowsAndEveryRequirementHasItsTitle) {
  const auto doc = drift::ds::scene::Scene(model, metamodel).build();
  bool ruleChecked = false;
  for (const auto& d : doc.diagrams) {
    for (const auto& n : d.nodes) EXPECT_EQ(byId.count(n), 1u) << d.name << " " << n;
    if (d.name == "how-a-rule-is-checked")
      ruleChecked = std::find(d.nodes.begin(), d.nodes.end(), "driftspec@drift@ds::check::Evaluator") != d.nodes.end();
  }
  EXPECT_TRUE(ruleChecked);
  for (const auto& n : doc.nodes)
    for (const auto& r : n.requirements) EXPECT_TRUE(doc.titles.count(r)) << r;
}

// @verifies VER-00083-5
TEST_F(TestSceneOfTheDesign, EachBehaviourOfTheDesignIsWrittenOnce) {
  const auto doc = drift::ds::scene::Scene(model, metamodel).build();
  std::set<std::string> seen;
  size_t calls = 0;
  for (const auto& b : doc.behaviours) {
    EXPECT_TRUE(seen.insert(b.id).second) << b.id;
    calls += b.calls.size();
  }
  EXPECT_GT(calls, 0u);  // how much a behaviour written once keeps the page small: test_scene_page_size.cpp (DS-452)
}

// @verifies VER-00081-1
TEST_F(TestSceneOfTheDesign, HidingPrivateMembersMakesNoBoxWider) {
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    if (!lean.shown[i] || nodes[i].kind == "row") continue;
    EXPECT_LE(lean.boxes[i].w, full.boxes[i].w + 0.01) << nodes[i].id;
  }
}

TEST_F(TestSceneOfTheDesign, EveryBoxNestsInItsParentApartFromItsSiblings) { nestsAndKeepsApart(false); }

TEST_F(TestSceneOfTheDesign, WithPrivateMembersHiddenEveryBoxStillNestsAndKeepsApart) {
  int hidden = 0;
  for (std::size_t i = 0; i < nodes.size(); ++i) hidden += lean.shown[i] ? 0 : 1;
  EXPECT_GT(hidden, 30);
  nestsAndKeepsApart(true);
}

}  // namespace
