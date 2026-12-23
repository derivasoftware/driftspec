// @verifies VER-00980-1
#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A parameter written with its default, as the code writes it (REQ-00026-2, DS-333): it parses, the model keeps the
/// default apart from the parameter's type, and a call may leave it out.
class TestParameterDefaults : public ::testing::Test {
 protected:
  /// The module run of the package ops, with this body, bound and checked.
  void read(const std::string& body) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    const auto file = parser.parseText("a.ds", "package ops {\n  module run {\n" + body + "\n  }\n}\n");
    ASSERT_FALSE(file.hasSyntaxErrors) << body << ": " << file.errorDetail;
    binder.bind(file);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  int count(const std::string& code) const {
    int n = 0;
    for (const auto& f : model.findings()) n += f.code == code;
    return n;
  }

  std::string message(const std::string& code) const {
    for (const auto& f : model.findings())
      if (f.code == code) return f.message;
    return "";
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestParameterDefaults, ADefaultIsWrittenAfterTheTypeAndKeptApartFromIt) {
  read("function run(*command: str, timeout: int = 1800, env: dict[str, str] | None = None, mode: str = \"x\") -> str");
  const drift::ds::model::Entity* run = model.find("ops@run::run");
  ASSERT_NE(run, nullptr);
  ASSERT_EQ(run->params.size(), 4u);
  EXPECT_EQ(run->params[0].defaultValue, "");
  EXPECT_EQ(run->params[1].type, "int");
  EXPECT_EQ(run->params[1].defaultValue, "1800");
  EXPECT_EQ(run->params[2].type, "dict[str, str] | None");
  EXPECT_EQ(run->params[2].defaultValue, "None");
  EXPECT_EQ(run->params[3].defaultValue, "\"x\"");
  // what the operation takes reads as before: its parameters' heads, without what each may be left as
  EXPECT_EQ(run->fields.at("params"), "*command: str, timeout: int, env: dict[str, str] | None, mode: str");
}

TEST_F(TestParameterDefaults, ACallMayLeaveOutTheParametersWithADefaultAndNoOther) {
  read(
      "function fetch(url: str, timeout: int = 30, retries: int = 3) -> str\n"
      "function main() -> int\n"
      "sequence main {\n"
      "  -> fetch(url)\n"
      "  -> fetch(url, 10)\n"
      "  -> fetch(url, 10, 5)\n"
      "}");
  EXPECT_EQ(count("E-MSG-ARITY"), 0);
}

TEST_F(TestParameterDefaults, ACallThatPassesTooFewOrTooManyIsToldTheRange) {
  read(
      "function fetch(url: str, timeout: int = 30) -> str\n"
      "function main() -> int\n"
      "sequence main {\n"
      "  -> fetch()\n"
      "  -> fetch(url, 10, 5)\n"
      "}");
  EXPECT_EQ(count("E-MSG-ARITY"), 2);
  EXPECT_NE(message("E-MSG-ARITY").find("takes 1 to 2 parameters"), std::string::npos) << message("E-MSG-ARITY");
}

TEST_F(TestParameterDefaults, ADefaultBeforeARequiredParameterIsTakenAsWritten) {
  // Python's def f(a=1, *, b): a default before one with none is the code's to allow, not ds's (REQ-00980-1)
  read(
      "function f(a: int = 1, b: int) -> int\n"
      "function main() -> int\n"
      "sequence main {\n"
      "  -> f(x)\n"
      "  -> f(x, y)\n"
      "}");
  EXPECT_EQ(count("E-MSG-ARITY"), 0);
  EXPECT_EQ(model.find("ops@run::f")->params[0].defaultValue, "1");
}

TEST_F(TestParameterDefaults, ACallBothOverloadsTakeIsAmbiguous) {
  // f(a) and f(a, b = 1) both take one argument: such a call calls neither (REQ-00253-1); two arguments call the second
  read(
      "function f(a: int) -> int\n"
      "function f(a: int, b: int = 1) -> int\n"
      "function main() -> int\n"
      "sequence main {\n"
      "  -> f(x)\n"
      "  -> f(x, y)\n"
      "}");
  EXPECT_EQ(count("W-NAME-AMBIGUOUS"), 1) << message("W-NAME-AMBIGUOUS");
  EXPECT_EQ(count("E-MSG-ARITY"), 0);
}

}  // namespace
