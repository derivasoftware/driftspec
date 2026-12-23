// @verifies VER-00094-4
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// A drawing loads only the steps of the check it reads (DS-376): every diagram of every kind is drawn, in every
/// format, byte for byte as it is drawn after the whole check; a step it does without changes nothing it shows.
class TestDrawingSteps : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const std::vector<std::string> formats{"svg", "text", "cells", "ir", "layout"};

  /// The .ds files under a directory of the repository, by path, as an editor holds them.
  static drift::ds::api::Files filesOf(const std::string& dir) {
    drift::ds::api::Files files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(std::string(DRIFTSPEC_SOURCE_DIR) + "/" + dir)) {
      if (entry.path().extension() != ".ds") continue;
      std::ifstream in(entry.path());
      std::stringstream text;
      text << in.rdbuf();
      files[entry.path().generic_string()] = text.str();
    }
    return files;
  }

  /// Each diagram drawn in each format from a workspace loaded for the whole model and from one loaded to draw it.
  void expectDrawnAlike(const drift::ds::api::Files& files, const std::vector<std::string>& diagrams) const {
    const drift::ds::api::Workspace whole = drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Model);
    for (const auto& diagram : diagrams) {
      const drift::ds::api::Workspace drawing =
          drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Drawing, diagram);
      for (const auto& format : formats) {
        const std::string expected = whole.render(diagram, format, 0);
        EXPECT_FALSE(expected.empty()) << diagram << " " << format;
        EXPECT_EQ(drawing.render(diagram, format, 0), expected) << diagram << " " << format;
      }
      EXPECT_EQ(drawing.render(diagram, "svg", 480), whole.render(diagram, "svg", 480)) << diagram << " wrapped";
    }
  }

  /// A diagram's IR from the files bound and checked by the steps given, as a test chooses them.
  std::string irWith(const drift::ds::api::Files& files, const std::string& diagram, const drift::ds::check::Selection& selection) const {
    drift::ds::model::Model model{metamodel};
    drift::ds::bind::Binder binder(model, metamodel);
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    for (const auto& f : files) binder.bind(parser.parseText(f.first, f.second));
    drift::ds::check::CheckerFactory::make(model, metamodel, selection)->run(binder.notes());
    return drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram);
  }

  /// DriftSpec's design with a table of its rules, written as rows and columns: whether each holds; and two views as
  /// wide as a step reaches, the test's own since the design's diagrams are each one question (DS-505): every class
  /// of check, whose stereotypes derivation gives, and every ds module closed, whose arrows behaviour typing gives.
  static drift::ds::api::Files designWithTable() {
    drift::ds::api::Files files = filesOf("design");
    files["tables.ds"] =
        "diagram T_DrawnRules {\n"
        "  kind: table\n"
        "  for rule r in driftspec@drift@ds\n"
        "  column rule: r.title\n"
        "  column model: r.holds\n"
        "}\n"
        "diagram T_DrawnClasses {\n"
        "  kind: class\n"
        "  include: driftspec@drift@ds::check::*\n"
        "  show: ownership\n"
        "}\n"
        "diagram T_DrawnModules {\n"
        "  kind: class\n"
        "  include: driftspec@drift@ds::*\n"
        "  open: driftspec@drift@ds\n"
        "}\n";
    return files;
  }
};

TEST_F(TestDrawingSteps, EveryKindOfDiagramOfTheDesignIsDrawnAsAfterTheWholeCheck) {
  // classes (with relations and derived stereotypes), the HLD (with what behaviours call), an interface, a requirement
  // tree, a sequence, and a table written as rows and columns, whose cells are the rules' answers
  expectDrawnAlike(designWithTable(), {"how-a-rule-is-checked", "engine-modules", "the-command-line", "packages-the-high-level-design",
                                       "how-a-diagram-is-drawn", "T_DrawnRules"});
}

TEST_F(TestDrawingSteps, AStateMachineAndItsTableAreDrawnAsAfterTheWholeCheck) {
  expectDrawnAlike(filesOf("examples/states"), {"CL_Link", "ST_Link", "TB_Link", "SEQ_Lifetime"});
}

TEST_F(TestDrawingSteps, TheApiDrawsADiagramAsTheWorkspaceLoadedWholeDoes) {
  const drift::ds::api::Files files = filesOf("examples/shop");
  const drift::ds::api::Workspace whole = drift::ds::api::Workspace::madeFor(metamodel, files);
  for (const std::string diagram : {"CL_Shop", "HLD_ShopSales", "SEQ_Buy", "TOUR_Buy"})
    for (const auto& format : formats)  // all five: cells and layout as the workspace draws them, not as text (DS-453)
      EXPECT_EQ(drift::ds::api::Api(metamodel).render(files, diagram, format, 0), whole.render(diagram, format, 0))
          << diagram << " " << format;
}

/// The comparison sees a step a drawing needs: without the rules a table of them has no rows, without derivation
/// a class loses its stereotypes, without behaviour typing the HLD loses what its boxes call.
TEST_F(TestDrawingSteps, AStepADrawingReadsChangesItWhenItIsLeftOut) {
  using drift::ds::check::Selection;
  using drift::ds::check::Step;
  const drift::ds::api::Files files = designWithTable();
  const Selection drawing = Selection::of({Step::Linker, Step::Behaviour, Step::Derivation});
  const Selection every = Selection::every();
  EXPECT_EQ(irWith(files, "T_DrawnRules", drawing.with(Step::Rules)), irWith(files, "T_DrawnRules", every));
  EXPECT_NE(irWith(files, "T_DrawnRules", drawing), irWith(files, "T_DrawnRules", every));
  EXPECT_NE(irWith(files, "T_DrawnClasses", Selection::of({Step::Linker, Step::Behaviour})), irWith(files, "T_DrawnClasses", every));
  EXPECT_NE(irWith(files, "T_DrawnModules", Selection::of({Step::Linker, Step::Derivation})), irWith(files, "T_DrawnModules", every));
}

}  // namespace
