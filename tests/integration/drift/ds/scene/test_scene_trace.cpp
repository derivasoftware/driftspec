// @verifies VER-00087-1
#include <gtest/gtest.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/viewer/ViewerPage.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/scene/ModelIdentities.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The requirements a reader lists in the viewer (REQ-00078-1), over examples/hola: SREQ-00001-1
/// is refined by REQ-00001-1, which Greeter answers to and VER-00001-1 proves with the two tests it is given.
class TestSceneTrace : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::scene::SceneDocument doc;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    model.annotate(
        "VER-00001-1", "tests",
        "tests/unit/core/test_greeter.cpp::TestGreeter.GreetsByName\ntests/unit/core/test_greeter.cpp::TestGreeter.RejectsAnEmptyName");
    doc = drift::ds::scene::Scene(model, metamodel).build();
  }

  const drift::core::scene::Requirement& requirement(const std::string& id) const {
    for (const auto& r : doc.requirements)
      if (r.id == id) return r;
    throw std::runtime_error("no requirement " + id);
  }

  const drift::core::scene::Verification& verification(const std::string& id) const {
    for (const auto& v : doc.verifications)
      if (v.id == id) return v;
    throw std::runtime_error("no verification " + id);
  }

  static bool has(const std::vector<std::string>& in, const std::string& what) { return std::find(in.begin(), in.end(), what) != in.end(); }

  static std::string packedIn(const std::string& page) {
    const auto at = page.find("const PACKED='") + std::string("const PACKED='").size();
    return drift::core::format::common::Packing::unpack(page.substr(at, page.find('\'', at) - at));
  }
};

TEST_F(TestSceneTrace, EveryRequirementAndConstraintIsListedWithTheOneItRefines) {
  EXPECT_EQ(doc.requirements.size(), 9u);  // three system requirements, three requirements, one constraint, two use cases
  EXPECT_EQ(requirement("REQ-00001-1").parent, "SREQ-00001-1");
  EXPECT_EQ(requirement("REQ-00003-1").parent, "SREQ-00003-1");
  EXPECT_EQ(requirement("SREQ-00001-1").parent, "");
  EXPECT_EQ(requirement("CST-00001-1").kind, "constraint");
  EXPECT_EQ(requirement("REQ-00001-1").title, "The greeter shall build the greeting of a name");
  EXPECT_EQ(requirement("REQ-00001-1").status, "draft");
  EXPECT_EQ(requirement("REQ-00001-1").scope, "hola@core");  // where it is written
}

TEST_F(TestSceneTrace, WhatAnswersToARequirementIsTheNodeThatStandsForIt) {
  EXPECT_TRUE(has(requirement("REQ-00001-1").nodes, "hola@core::Greeter"));
  EXPECT_TRUE(has(requirement("SREQ-00001-1").nodes, "hola@shell::greet"));  // an operation of an interface
  EXPECT_TRUE(has(requirement("REQ-00002-1").nodes, "hola@app::main"));
  EXPECT_TRUE(has(requirement("CST-00001-1").nodes, "hola@web"));  // a constraint, through the views of web
}

TEST_F(TestSceneTrace, AVerificationCarriesItsMethodItsTestsAndWhatItProves) {
  const auto& v = verification("VER-00001-1");
  EXPECT_EQ(v.method, "test");
  EXPECT_EQ(v.requirements, std::vector<std::string>{"REQ-00001-1"});
  ASSERT_EQ(v.tests.size(), 2u);
  EXPECT_EQ(v.tests[0], "tests/unit/core/test_greeter.cpp::TestGreeter.GreetsByName");
}

// @verifies VER-00092-1
TEST_F(TestSceneTrace, AUseCaseIsListedWithItsContractItsOutcomesAndWhatRealisesIt) {
  const auto& generic = requirement("UC-00001-1");
  EXPECT_EQ(generic.kind, "usecase");
  EXPECT_EQ(generic.signature, "greet(name: string) -> core::Greeting");
  ASSERT_EQ(generic.outcomes.size(), 2u);
  EXPECT_EQ(generic.outcomes[0].name, "default");  // the ending that goes well comes first
  EXPECT_EQ(generic.outcomes[1].returns, "none");
  EXPECT_EQ(generic.binds, (std::vector<std::string>{"SREQ-00001-1", "SREQ-00002-1"}));
  EXPECT_TRUE(has(generic.nodes, "hola@shell::greet"));       // the operation that realises it
  EXPECT_EQ(requirement("UC-00002-1").parent, "UC-00001-1");  // the specific under the generic
  EXPECT_TRUE(has(requirement("UC-00002-1").nodes, "hola@web::greet"));
}

TEST_F(TestSceneTrace, ThePageListsTheRequirementsInTheBottomPanel) {
  drift::core::emit::JsonSink sink(false, true);  // lent as a door lends it, checked (DS-397)
  const std::string page = drift::core::viewer::ViewerPage(drift::ds::scene::ModelIdentities::shared())
                               .write(drift::ds::scene::Scene(model, metamodel).build(), {"hola"}, sink);
  const std::string scene = packedIn(page);
  EXPECT_NE(scene.find("[\"reqs\",\"requirements\"", scene.find("\"buttons\":")), std::string::npos);  // a tab beside the tours
  EXPECT_NE(scene.find("\"requirement\":[\"id\",\"kind\",\"title\",\"status\",\"text\",\"parent\",\"scope\",\"nodes\",\"signature\","
                       "\"outcomes\",\"binds\"]"),
            std::string::npos);
  EXPECT_NE(scene.find("\"VER-00001-1\""), std::string::npos);
}

}  // namespace
