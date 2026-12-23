// @verifies VER-00097-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A box declares that it uses an interface another box offers (REQ-00088-1): @consumes binds a
/// consumes relation, the same in the box or in an extension block in another file.
class TestUses : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};

  void load(const std::vector<std::pair<std::string, std::string>>& files) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : files) {
      const auto parsed = parser.parseText(f.first, f.second);
      ASSERT_FALSE(parsed.hasSyntaxErrors) << f.first << ": " << parsed.errorDetail;
      binder.bind(parsed);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  }

  bool consumes(const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all())
      if (r.kind == "consumes" && r.from == from && r.to == to) return true;
    return false;
  }

  std::vector<std::string> codes() const {
    std::vector<std::string> out;
    for (const auto& f : model.findings()) out.push_back(f.code);
    return out;
  }

  static constexpr const char* kSystem =
      "package sistema {\n"
      "  package broker {\n"
      "    interface publish {\n"
      "      kind: library\n"
      "    }\n"
      "    interface observe {\n"
      "      kind: library\n"
      "    }\n"
      "  }\n"
      "  package protocol {\n"
      "    module messages {\n"
      "      dataclass Dato { }\n"
      "    }\n"
      "  }\n";
};

TEST_F(TestUses, APackageAModuleOrAClassUsesAnInterfaceOfAnotherBox) {
  load({{"a.ds", std::string(kSystem) + "  package service {\n"
                                        "    @consumes sistema@broker@publish\n"
                                        "  }\n"
                                        "  package tui {\n"
                                        "    module screen {\n"
                                        "      @consumes sistema@broker@observe\n"
                                        "      class View {\n"
                                        "        @consumes sistema@broker@observe\n"
                                        "        + show(n: int) -> none\n"
                                        "      }\n"
                                        "    }\n"
                                        "  }\n"
                                        "}\n"}});
  EXPECT_TRUE(consumes("sistema@service", "sistema@broker@publish"));
  EXPECT_TRUE(consumes("sistema@tui@screen", "sistema@broker@observe"));
  EXPECT_TRUE(consumes("sistema@tui@screen::View", "sistema@broker@observe"));
  for (const auto& c : codes()) EXPECT_TRUE(c.rfind("W-OPERATION", 0) == 0) << c;  // nothing about the uses
}

TEST_F(TestUses, AUseWrittenInAnotherFileBindsTheSame) {
  load({{"a.ds", std::string(kSystem) + "  package service { }\n  package web { }\n}\n"},
        {"wiring.ds",  // the system's wiring, apart from the boxes it connects
         "package sistema {\n"
         "  package service {\n"
         "    @consumes sistema@broker@publish\n"
         "  }\n"
         "  package web {\n"
         "    @consumes sistema@broker@observe\n"
         "  }\n"
         "}\n"}});
  EXPECT_TRUE(consumes("sistema@service", "sistema@broker@publish"));
  EXPECT_TRUE(consumes("sistema@web", "sistema@broker@observe"));
}

TEST_F(TestUses, AUseOfSomethingThatIsNoInterfaceIsReportedAndNotBound) {
  load({{"a.ds", std::string(kSystem) + "  package service {\n"
                                        "    @consumes sistema@protocol@messages::Dato\n"
                                        "  }\n"
                                        "}\n"}});
  int kind = 0;
  for (const auto& c : codes()) kind += c == "E-RELATION-KIND" ? 1 : 0;
  EXPECT_EQ(kind, 1);
  for (const auto& r : model.index().all()) EXPECT_FALSE(r.kind == "consumes" && r.from == "sistema@service") << r.to;
}

TEST_F(TestUses, AnAnnotationMeansWhatTheMetamodelSaysWhereverItIsWritten) {
  const auto uses = metamodel.annotationOf("consumes");
  EXPECT_EQ(uses.relation, "consumes");
  EXPECT_EQ(uses.target, drift::ds::model::Kind::Interface);
  EXPECT_EQ(metamodel.annotationOf("whatever").relation, "refers");  // a word with no meaning stays a plain link
  EXPECT_EQ(metamodel.annotationOf("requirement").onVerification, "verifies");
  for (const auto& a : metamodel.annotations()) {
    if (a.relation == "refers" || a.name.rfind("@", 0) != 0) continue;
    EXPECT_NE(metamodel.relationOf(a.relation), nullptr) << a.name;
    if (!a.onVerification.empty()) {
      EXPECT_NE(metamodel.relationOf(a.onVerification), nullptr) << a.name;
    }
  }
}

}  // namespace
