// W-USECASE-UNREALISED, generated from the driftspec domain (DS-596): UseCaseChecks::run over a workspace bound and
// checked here, so each base and realisation is linked, as UseCaseContracts runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/UseCaseChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The use cases UseCaseChecks::run says nothing realises, over a workspace written here.
std::set<std::string> unrealised(const std::string& text) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds", text));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::UseCaseChecks::run(context, out);
  std::set<std::string> subjects;
  for (const auto& f : out) subjects.insert(f.subject);
  return subjects;
}

}  // namespace

TEST(TestUseCaseChecks, AUseCaseIsRealisedByAnOperationOrBySpecialisationAtAnyDepth) {
  EXPECT_EQ(unrealised("package p {\n"
                       "  usecase UC-00001-1 {\n    title: Direct\n  }\n"
                       "  usecase UC-00002-1 {\n    title: Two down\n  }\n"
                       "  usecase UC-00003-1 : UC-00002-1 {\n    title: Between\n  }\n"
                       "  usecase UC-00004-1 : UC-00003-1 {\n    title: Realised\n  }\n"
                       "  usecase UC-00005-1 {\n    title: Nothing\n  }\n"
                       "  interface shell {\n    kind: cli\n"
                       "    operation one() -> none : UC-00001-1\n    operation four() -> none : UC-00004-1\n  }\n"
                       "}\n"),
            (std::set<std::string>{"UC-00005-1"}));
}

TEST(TestUseCaseChecks, ItNeedsTheLinkerThatRelatesARealisationAndABase) {
  EXPECT_EQ(drift::ds::check::UseCaseChecks::needs(), (std::vector<std::string>{"linker"}));
}
