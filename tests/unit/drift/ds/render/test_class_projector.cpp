#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/ClassProjector.hpp"

namespace {

/// A class diagram's body (DS-369): the boxes a diagram takes, and the cut it is lifted onto.
class TestClassProjector : public ::testing::Test {
 protected:
  /// The diagram `name` of tests/corpus/`corpus`, its model read and checked.
  const drift::ds::model::Entity& diagram(const std::string& corpus, const std::string& name) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return *model.find("diagram:" + name);
  }

  static const drift::core::render::IrNode* node(const drift::core::render::IrDocument& body, const std::string& id) {
    for (const auto& n : body.nodes) {
      if (n.id == id) return &n;
    }
    return nullptr;
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestClassProjector, TheBoxesADiagramIncludesAreItsNodesInTheirModule) {
  const drift::core::render::IrDocument body = drift::ds::render::ClassProjector(model, metamodel).project(diagram("static", "CL_Model"));
  ASSERT_NE(node(body, "ds@ds"), nullptr);
  EXPECT_EQ(node(body, "ds@ds")->kind, "container");
  ASSERT_NE(node(body, "ds@ds::Check"), nullptr);
  EXPECT_EQ(node(body, "ds@ds::Check")->parent, "ds@ds");
  EXPECT_TRUE(body.kind.empty());  // the head is IrExport's: a projector writes the body alone
  EXPECT_TRUE(body.title.empty());
}

TEST_F(TestClassProjector, ACutWrittenClosesTheBoxesItSaysAndWhatTheyHoldIsNotDrawn) {
  const drift::core::render::IrDocument body = drift::ds::render::ClassProjector(model, metamodel).project(diagram("cut", "HLD_Open"));
  ASSERT_NE(node(body, "shop@bank"), nullptr);
  EXPECT_EQ(node(body, "shop@bank")->kind, "box");  // closed: one box, its classifier its kind
  EXPECT_EQ(node(body, "shop@bank")->classifier, "package");
  ASSERT_NE(node(body, "shop@sales"), nullptr);
  EXPECT_EQ(node(body, "shop@sales")->kind, "container");  // open: drawn around what it holds
  EXPECT_TRUE(body.kind.empty());                          // the head is IrExport's: a projector writes the body alone
  EXPECT_TRUE(body.title.empty());
}
}  // namespace
