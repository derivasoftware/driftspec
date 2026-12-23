// @verifies VER-00029-2
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A message that names an attribute calls nothing (DS-1104): the metamodel relates calls to a function, a method or an
/// operation alone, so it relates no calls, its count is not judged, and it is W-MSG-UNDECLARED, saying what the member
/// is, through a participant, on self and on the class.
class TestMessageToAttribute : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::string& text) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("m.ds", text);
    ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  std::vector<std::string> said(const std::string& code) const {
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == code) out.push_back(f.message);
    return out;
  }
};

TEST_F(TestMessageToAttribute, AMessageNamingAnAttributeCallsNothingAndSaysWhatTheMemberIs) {
  load(
      "package p {\n  module m {\n    class Board {\n      + key: int\n      + reads() -> int\n    }\n"
      "    sequence Board::reads {\n      -> key(1)\n    }\n"
      "    function caller(board: Board) -> int\n"
      "    sequence caller {\n      -> board.key(1)\n      -> Board::key(1)\n    }\n  }\n}\n");
  EXPECT_EQ(said("W-MSG-UNDECLARED"),
            (std::vector<std::string>{"Board::reads calls p@m::Board::key, which is an attribute of p@m::Board, not an operation",
                                      "caller calls p@m::Board::key, which is an attribute of p@m::Board, not an operation",
                                      "caller calls p@m::Board::key, which is an attribute of p@m::Board, not an operation"}));
  EXPECT_TRUE(said("E-MSG-ARITY").empty());
  EXPECT_TRUE(said("W-MSG-NOT-STATIC").empty());
  for (const auto& r : model.index().all()) EXPECT_NE(r.kind, "calls") << r.from << " -> " << r.to;
}

TEST_F(TestMessageToAttribute, AnAttributeAndAMethodOfOneNameAreOneIdentityTwiceAndTheFirstDeclaredIsWhatTheMessageNames) {
  // one name is one identity (E-DUPLICATE-IDENTITY): the attribute first, the message names the attribute
  load(
      "package p {\n  module m {\n    class Box {\n      + size: int\n      + size() -> int\n    }\n"
      "    function caller(box: Box) -> int\n    sequence caller {\n      -> box.size()\n    }\n  }\n}\n");
  EXPECT_EQ(said("E-DUPLICATE-IDENTITY").size(), 1u);
  EXPECT_EQ(said("W-MSG-UNDECLARED"),
            (std::vector<std::string>{"caller calls p@m::Box::size, which is an attribute of p@m::Box, not an operation"}));
}

TEST_F(TestMessageToAttribute, TheMethodDeclaredFirstIsCalled) {
  load(
      "package p {\n  module m {\n    class Box {\n      + size() -> int\n      + size: int\n    }\n"
      "    function caller(box: Box) -> int\n    sequence caller {\n      -> box.size()\n    }\n  }\n}\n");
  EXPECT_EQ(said("E-DUPLICATE-IDENTITY").size(), 1u);
  EXPECT_TRUE(said("W-MSG-UNDECLARED").empty());
}

}  // namespace
