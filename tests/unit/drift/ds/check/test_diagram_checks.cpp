// W-DIAGRAM-DEPTH, generated from the driftspec domain (DS-596): DiagramChecks::run over a workspace bound here, as
// DiagramCheck runs it, and what it needs to run.
#include <gtest/gtest.h>

#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Context.hpp"
#include "drift/ds/check/DiagramChecks.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// The diagrams DiagramChecks::run says `code` of, over a workspace written here.
std::set<std::string> said(const std::string& text, const std::string& code = "W-DIAGRAM-DEPTH") {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  const auto file = parser.parseText("a.ds", text);
  EXPECT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  binder.bind(file);
  const drift::ds::check::Context context(model, metamodel);
  std::vector<drift::core::finding::Finding> out;
  drift::ds::check::DiagramChecks::run(context, out);
  std::set<std::string> subjects;
  for (const auto& f : out)
    if (f.code == code) subjects.insert(f.subject);
  return subjects;
}

std::string diagram(const std::string& name, const std::string& depth) {
  return "diagram " + name + " {\n  kind: class\n  include: p@m::*\n  depth: " + depth + "\n}\n";
}

}  // namespace

TEST(TestDiagramChecks, ADepthIsStarOrDigitsThatFitAnInt) {
  const auto subjects = said(diagram("D_star", "*") + diagram("D_lead", "007") + diagram("D_max", "2147483647") +
                             diagram("D_over", "2147483648") + diagram("D_word", "lots"));
  EXPECT_EQ(subjects, (std::set<std::string>{"diagram:D_over", "diagram:D_word"}));
}

TEST(TestDiagramChecks, NeighboursAreDigitsThatFitAnIntWithNoStar) {
  // DS-1107, the diagrams of tests/identity/probe-neighbours
  const auto near = [](const std::string& name, const std::string& n) {
    return "diagram " + name + " {\n  kind: class\n  include: p@m::*\n  neighbours: " + n + "\n}\n";
  };
  const auto subjects = said(near("N_fits", "2") + near("N_zeros", "0002") + near("N_max", "2147483647") + near("N_past", "2147483648") +
                                 near("N_word", "two") + near("N_negative", "-1") + near("N_star", "*") + near("N_fraction", "1.5"),
                             "W-DIAGRAM-NEIGHBOURS");
  EXPECT_EQ(subjects,
            (std::set<std::string>{"diagram:N_past", "diagram:N_word", "diagram:N_negative", "diagram:N_star", "diagram:N_fraction"}));
}

TEST(TestDiagramChecks, ADiagramWithNoDepthIsNoFinding) { EXPECT_TRUE(said("diagram D {\n  kind: class\n  include: p@m::*\n}\n").empty()); }

TEST(TestDiagramChecks, ItReadsOnlyWhatTheBindersWriteSoItNeedsNoStep) { EXPECT_TRUE(drift::ds::check::DiagramChecks::needs().empty()); }
