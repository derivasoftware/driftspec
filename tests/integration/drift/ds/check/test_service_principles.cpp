// @verifies VER-00238-1
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "DesignRules.hpp"

namespace {

/// The principles of the service and its doors in C++, as rules of ds's design (DS-406, DS-476): a use case knows no
/// door, only UseCaseFactory names a use case, and neither the api nor the service holds a function. The design of ds
/// keeps every one, and the same design with one deliberate violation written into it is told which rule it breaks.
class TestServicePrinciples : public ::testing::Test {
 protected:
  using Edit = drift::ds::test::DesignRules::Edit;
  static std::vector<std::string> broken(const std::vector<Edit>& edits) { return drift::ds::test::DesignRules::broken(edits); }
  static bool has(const std::vector<std::string>& rules, const std::string& rule) { return drift::ds::test::DesignRules::has(rules, rule); }

  const std::string noDoor = "driftspec@drift@ds::service::use-cases-know-no-door";
  const std::string noSibling = "driftspec@drift@ds::service::no-use-case-knows-another";
  const std::string throughInterface = "driftspec@drift@ds::families-are-reached-through-their-interface";
  const std::string apiClasses = "driftspec@drift@ds::api::api-operations-belong-to-classes";
  const std::string serviceClasses = "driftspec@drift@ds::service::service-operations-belong-to-classes";
};

// @verifies VER-00237-1
// @verifies VER-00238-1
// @verifies VER-00239-1
TEST_F(TestServicePrinciples, TheDesignOfDsKeepsTheRulesOfTheService) {
  const std::vector<std::string> rules = broken({});
  for (const std::string& rule : {noDoor, noSibling, throughInterface, apiClasses, serviceClasses}) EXPECT_FALSE(has(rules, rule)) << rule;
}

/// A use case knows no door (REQ-00207-1): one that holds the workspace, one whose behaviour runs the command line's
/// main, and one that names the Python face's sink are each told.
// @verifies VER-00237-1
TEST_F(TestServicePrinciples, AUseCaseThatKnowsADoorIsTold) {
  const std::vector<std::string> api =
      broken({{"ds/service.ds", "    class CheckDesign : IUseCase {", "      - owns workspace_: api::Workspace\n"}});
  EXPECT_TRUE(has(api, noDoor));
  EXPECT_FALSE(has(api, throughInterface));  // the workspace is in no family: only the service's rule sees it
  const std::vector<std::string> app =
      broken({{"ds/service.ds", "    class HandModel : IUseCase {", "      + exitOf(argv: std::vector<std::string>) -> int\n"},
              {"ds/service.ds", "  module service {",
               "    sequence HandModel::exitOf {\n"
               "      -> app::main(argv) -> code\n"
               "      return code\n"
               "    }\n"}});
  EXPECT_TRUE(has(app, noDoor));  // a call is knowing too, with no local to depend on
  const std::vector<std::string> python =
      broken({{"ds/service.ds", "    class HandModel : IUseCase {", "      + into(sink: driftspec@driftspec@_native::PySink) -> void\n"}});
  EXPECT_TRUE(has(python, noDoor));
  EXPECT_FALSE(has(python, noSibling));
}

/// Only UseCaseFactory names a use case (REQ-00208-1): a door's class that names one is told by the convention of the
/// families (DS-405), whether it holds it, makes it in a behaviour or is handed it.
TEST_F(TestServicePrinciples, ADoorThatNamesAUseCaseIsTold) {
  const std::vector<std::string> held = broken({{"ds/api.ds", "    class Workspace {", "      - owns checks_: service::CheckDesign\n"}});
  EXPECT_TRUE(has(held, throughInterface));
  EXPECT_FALSE(has(held, noSibling));  // a door is no use case
  const std::vector<std::string> made =
      broken({{"ds/api.ds", "    sequence Workspace::run {", "      local checks: service::CheckDesign\n"}});
  EXPECT_TRUE(has(made, throughInterface));
  const std::vector<std::string> handed = broken({{"ds/api.ds", "    class Browser {", "      - see(sees: service::SeeDesign) -> void\n"}});
  EXPECT_TRUE(has(handed, throughInterface));
}

/// A use case that names another is in the family, which the convention of the families leaves free: the service's
/// own rule tells it (REQ-00208-1), as bind's, check's and render's do for their siblings.
TEST_F(TestServicePrinciples, AUseCaseThatKnowsAnotherIsTold) {
  const std::vector<std::string> rules =
      broken({{"ds/service.ds", "    class SeeDesign : IUseCase {", "      - owns checks_: CheckDesign\n"}});
  EXPECT_TRUE(has(rules, noSibling));
  EXPECT_FALSE(has(rules, throughInterface));  // a sibling of the family: only the service's rule sees it
  EXPECT_FALSE(has(rules, noDoor));
}

/// A function of the api is told, a public one or one hidden in the module (REQ-00209-1): how a cut file is read, what
/// the engine answers and how an identity is written are each a class's.
// @verifies VER-00239-1
TEST_F(TestServicePrinciples, AFunctionOfTheApiIsTold) {
  const std::vector<std::string> loose =
      broken({{"ds/api.ds", "  module api {", "    function unclosedBlock(text: std::string) -> int\n"}});
  EXPECT_TRUE(has(loose, apiClasses));
  EXPECT_FALSE(has(loose, serviceClasses));
  const std::vector<std::string> hidden =
      broken({{"ds/api.ds", "  module api {", "    - function unclosedBlock(text: std::string) -> int\n"}});
  EXPECT_TRUE(has(hidden, apiClasses));
}

/// A function of the service is told, a public one or one hidden in the module (REQ-00209-1): what a use case reads of
/// its request is the Request's.
// @verifies VER-00239-1
TEST_F(TestServicePrinciples, AFunctionOfTheServiceIsTold) {
  const std::vector<std::string> loose =
      broken({{"ds/service.ds", "  module service {", "    function number(request: Request, name: std::string) -> int\n"}});
  EXPECT_TRUE(has(loose, serviceClasses));
  EXPECT_FALSE(has(loose, apiClasses));
  const std::vector<std::string> hidden =
      broken({{"ds/service.ds", "  module service {", "    - function number(request: Request, name: std::string) -> int\n"}});
  EXPECT_TRUE(has(hidden, serviceClasses));
  EXPECT_FALSE(has(hidden, noDoor));
}

}  // namespace
