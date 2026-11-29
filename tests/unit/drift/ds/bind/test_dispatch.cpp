#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/INodeBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A binder that keeps the kinds of the nodes it is given, in order.
class Recorder : public drift::ds::bind::INodeBinder {
 public:
  explicit Recorder(std::vector<std::string> kinds) : kinds_(std::move(kinds)) {}
  std::vector<std::string> kinds() const override { return kinds_; }
  void bind(TSNode node, const drift::ds::bind::BindContext&) const override { seen.push_back(ts_node_type(node)); }
  mutable std::vector<std::string> seen;

 private:
  std::vector<std::string> kinds_;
};

/// Which binder binds a node (DS-355): found by the node's symbol; a node no binder takes is skipped.
class TestDispatch : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::core::parse::ParsedFile file =
      parser.parseText("a.ds", "package p {\n  requirement REQ-00001-1 {\n    title: The shop shall sell\n  }\n  module m {\n  }\n}\n");
  drift::core::parse::TreeReader reader{file};
  TSNode package() const { return ts_node_named_child(reader.root(), 0); }
};

TEST_F(TestDispatch, EachNodeGoesToTheBinderOfItsKind) {
  const Recorder artefacts({"requirement"});
  const Recorder boxes({"module"});
  const drift::ds::bind::Dispatch dispatch(parser.language(), {&artefacts, &boxes});
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
  ctx.children(package());
  EXPECT_EQ(artefacts.seen, std::vector<std::string>{"requirement"});
  EXPECT_EQ(boxes.seen, std::vector<std::string>{"module"});
}

TEST_F(TestDispatch, ANodeNoBinderTakesIsSkipped) {
  const Recorder artefacts({"requirement"});
  const drift::ds::bind::Dispatch dispatch(parser.language(), {&artefacts});
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
  ctx.children(package());  // the package's name and its module go to no binder
  EXPECT_EQ(artefacts.seen, std::vector<std::string>{"requirement"});
  EXPECT_EQ(dispatch.of(package()), nullptr);
  EXPECT_EQ(dispatch.of(ts_node_named_child(package(), 1)), &artefacts);
}

TEST_F(TestDispatch, AKindTheGrammarLacksOrTwoBindersTakeIsRefused) {
  const Recorder unknown({"no_such_node"});
  EXPECT_THROW(drift::ds::bind::Dispatch(parser.language(), {&unknown}), std::logic_error);
  const Recorder first({"requirement"});
  const Recorder second({"requirement"});
  EXPECT_THROW(drift::ds::bind::Dispatch(parser.language(), {&first, &second}), std::logic_error);
}

}  // namespace
