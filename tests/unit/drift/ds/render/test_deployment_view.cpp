#include <gtest/gtest.h>

#include <set>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/DeploymentView.hpp"

namespace {

/// A deployment diagram's body (DS-950): the deployments it includes as containers, what each holds drawn in it.
class TestDeploymentView : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    binder.bind(parser.parseText("a.ds", text));
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }
  drift::core::render::IrDocument project(const std::string& name) const {
    return drift::ds::render::DeploymentView(model).project(*model.find("diagram:" + name));
  }
  static const drift::core::render::IrNode* node(const drift::core::render::IrDocument& body, const std::string& id) {
    for (const auto& n : body.nodes)
      if (n.id == id) return &n;
    return nullptr;
  }

  static constexpr const char* kTwo =
      "package p {\n"
      "  module m { }\n"
      "  deployment lib {\n"
      "    kind: library\n"
      "    module own { }\n"
      "  }\n"
      "  deployment app {\n"
      "    kind: executable\n"
      "    @contains p@m\n"
      "    @contains p@lib\n"
      "  }\n"
      "}\n";
};

TEST_F(TestDeploymentView, EachDeploymentIncludedIsAContainerAndWhatItHoldsIsDrawnInIt) {
  load(std::string(kTwo) + "diagram d {\n  kind: deployment\n  include: p@app\n}\n");
  const auto body = project("d");
  const auto* app = node(body, "p@app");
  ASSERT_NE(app, nullptr);
  EXPECT_EQ(app->kind, "container");
  const auto* m = node(body, "p@app::m");
  ASSERT_NE(m, nullptr);
  EXPECT_EQ(m->parent, "p@app");
  EXPECT_EQ(m->refs.at("home"), "p@m");             // a copy outside its home knows it
  const auto* own = node(body, "p@app::lib::own");  // what a captured deployment nests: drawn in its copy
  ASSERT_NE(own, nullptr);
  EXPECT_EQ(own->parent, "p@app::lib");
}

TEST_F(TestDeploymentView, InItsHomeABoxIsItselfWithNoHome) {
  load(std::string(kTwo) + "diagram d {\n  kind: deployment\n  include: p@lib\n}\n");
  const auto body = project("d");
  const auto* own = node(body, "p@lib::own");
  ASSERT_NE(own, nullptr);
  EXPECT_EQ(own->refs.count("home"), 0U);
  EXPECT_TRUE(own->title.empty());
}

TEST_F(TestDeploymentView, NoTwoNodesShareAnId) {
  load(std::string(kTwo) + "diagram d {\n  kind: deployment\n  include: p@app, p@lib\n}\n");
  std::set<std::string> ids;
  for (const auto& n : project("d").nodes) EXPECT_TRUE(ids.insert(n.id).second) << n.id;
}

TEST_F(TestDeploymentView, NoDeploymentIncludedIsANotice) {
  load(std::string(kTwo) + "diagram d {\n  kind: deployment\n  include: p@m\n}\n");
  const auto body = project("d");
  EXPECT_TRUE(body.nodes.empty());
  EXPECT_FALSE(body.notice.empty());
}

}  // namespace
