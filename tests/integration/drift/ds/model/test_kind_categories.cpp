// @verifies VER-01308-2
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// What a kind is part of (REQ-00264-2, DS-427), over examples/hola, as the metamodel gives it and the doors write it.
class TestKindCategories : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model = load();

  drift::ds::model::Model load() const {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    return drift::ds::api::Api(metamodel).load(parser.parseDirectory(std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola"));
  }
};

// @verifies VER-00284-1
TEST_F(TestKindCategories, TheExportAndTheSceneSayEachKindsCategoryAsTheMetamodelGivesIt) {
  std::map<std::string, std::string> given;
  for (const auto& k : metamodel.kinds()) given[metamodel.nameOf(k.kind)] = drift::ds::model::Metamodel::categoryName(k.category);
  // the export: each kind of its metamodel with its category
  const auto exported = drift::core::emit::SinkFactory::json(false);
  drift::ds::exporter::JsonExport(metamodel).render(model, *exported);
  const auto doc = nlohmann::json::parse(exported->result());
  std::map<std::string, std::string> written;
  for (const auto& k : doc["metamodel"]["kinds"]) written[k["kind"].get<std::string>()] = k["category"].get<std::string>();
  EXPECT_EQ(written, given);
  // the scene: the same, for the viewer to group by
  const auto scened = drift::core::emit::SinkFactory::json(false);
  drift::ds::format::DescriptionFactory::scene(drift::ds::scene::Scene(model, metamodel).build())->describe(*scened);
  const auto scene = nlohmann::json::parse(scened->result());
  std::map<std::string, std::string> grouped;
  for (const auto& [kind, category] : scene["categories"].items()) grouped[kind] = category.get<std::string>();
  EXPECT_EQ(grouped, given);
  // five, each with a kind of its own
  std::map<std::string, int> per;
  for (const auto& g : given) ++per[g.second];
  EXPECT_EQ(per.size(), 5u);
  EXPECT_EQ(given.at("state"), "logic");
  EXPECT_EQ(given.at("operator"), "structure");
  EXPECT_EQ(given.at("outcome"), "artefact");
  EXPECT_EQ(given.at("diagram"), "view");
}

/// A sequence's and a frame's messages and frames and a walkthrough's steps are named by their place, so only a
/// sequence, a frame and a diagram keep their children in the order written; every other kind finds its children by
/// name (REQ-01308-2, DS-1058).
TEST_F(TestKindCategories, OnlyASequenceAFrameAndADiagramKeepTheirChildrenInTheOrderWritten) {
  std::set<std::string> ordered;
  for (const auto& k : metamodel.kinds()) {
    EXPECT_EQ(k.ordered, drift::ds::model::Metamodel::keepsOrder(k.kind));
    if (k.ordered) ordered.insert(metamodel.nameOf(k.kind));
  }
  EXPECT_EQ(ordered, (std::set<std::string>{"sequence", "frame", "diagram"}));
}

/// The relations the checker makes are the derived ones: what the linker writes from the files has none of them, and
/// every kind of relation the rest of the check adds is marked derived, over ds's own design and the state machines
/// example (REQ-01308-2).
TEST_F(TestKindCategories, TheRelationsTheCheckerMakesAreMarkedDerived) {
  std::set<std::string> derived;
  for (const auto& r : metamodel.relations()) {
    if (r.derived) derived.insert(r.kind);
  }
  EXPECT_EQ(derived, (std::set<std::string>{"calls", "expands-to", "couples-transient", "couples-structural", "sends", "on", "does"}));
  const drift::ds::api::Api api(metamodel);
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  std::set<std::string> written, made;
  for (const std::string folder : {std::string(DRIFTSPEC_SOURCE_DIR) + "/design", std::string(DRIFTSPEC_EXAMPLES_DIR) + "/states"}) {
    const auto files = parser.parseDirectory(folder);
    const auto linked = api.checked(api.bound(files), drift::ds::check::Selection::of({drift::ds::check::Step::Linker}));
    for (const auto& r : linked.index().all()) written.insert(r.kind);
    const auto checked = api.checked(api.bound(files), drift::ds::check::Selection::every());
    for (const auto& r : checked.index().all()) made.insert(r.kind);
  }
  for (const std::string& kind : derived) EXPECT_EQ(written.count(kind), 0u) << kind << " is written by the linker";
  for (const std::string& kind : made) {
    if (written.count(kind) == 0) EXPECT_EQ(derived.count(kind), 1u) << kind << " comes with the check";
  }
  EXPECT_GT(made.count("calls"), 0u);
  EXPECT_GT(made.count("on"), 0u);
}

}  // namespace
