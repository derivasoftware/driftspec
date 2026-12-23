// @verifies VER-01482-1
#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// One row: a design (a folder under the source tree, or a text), a code it is checked to, and one entity the
/// finding's message names besides its subject, which the finding must bind (DS-1121, REQ-01482-1); "" when what it
/// names is only expected, declared outside the design, and it must bind nothing.
struct Row {
  std::string folder;  ///< under the source tree; "" when the design is `text`
  std::string text;
  std::string code;
  std::string bound;  ///< "" for nothing
};

/// The findings a design is checked to, by every step, as an export checks it, its coverage too: both are written to
/// the facts.
std::vector<drift::core::finding::Finding> checked(const drift::ds::model::Metamodel& metamodel, const Row& row) {
  const drift::ds::api::Api api(metamodel);
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const std::vector<drift::core::parse::ParsedFile> files =
      row.folder.empty() ? std::vector<drift::core::parse::ParsedFile>{parser.parseText("m.ds", row.text)}
                         : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/" + row.folder);
  const drift::ds::model::Model model = api.checked(api.bound(files), drift::ds::check::Selection::every());
  std::vector<drift::core::finding::Finding> out = model.findings();
  out.insert(out.end(), model.coverage().begin(), model.coverage().end());
  return out;
}

/// Each finding of `row.code`, said with its subject and what it binds, to read on a failure.
std::string listed(const std::vector<drift::core::finding::Finding>& findings, const std::string& code) {
  std::string out;
  for (const auto& f : findings) {
    if (f.code != code) continue;
    out += f.subject + " binds";
    for (const auto& b : f.bound) out += " " + b;
    out += " | " + f.message + "\n";
  }
  return out;
}

/// Each row's code is reported, some finding of it binds the entity the row names, and none binds its own subject.
void bindsWhatItNames(const std::vector<Row>& rows) {
  const drift::ds::model::Metamodel metamodel;
  for (const Row& row : rows) {
    const auto findings = checked(metamodel, row);
    bool reported = false, bound = false;
    for (const auto& f : findings) {
      if (f.code != row.code) continue;
      reported = true;
      bound = bound || (row.bound.empty() ? f.bound.empty() : std::find(f.bound.begin(), f.bound.end(), row.bound) != f.bound.end());
      EXPECT_EQ(std::find(f.bound.begin(), f.bound.end(), f.subject), f.bound.end()) << row.code << ": binds its subject";
    }
    EXPECT_TRUE(reported) << row.code << " in " << row.folder << " is not reported";
    EXPECT_TRUE(bound) << row.code << " in " << row.folder << " binds no " << (row.bound.empty() ? "nothing" : row.bound) << ":\n"
                       << listed(findings, row.code);
  }
}

/// A message's findings bind the boxes, operations and types they name besides the sequence they are about: the
/// type that does not declare a call, the operation called on its class, the box a story or a use case sends to,
/// the class a state's event is not an operation of, and the declared types of an argument or a return that do not
/// meet; what is declared outside the design binds nothing (DS-1121, family 1).
TEST(TestFindingsBindWhatTheyName, AMessagesFindingsBindWhatTheyName) {
  bindsWhatItNames({
      {"tests/corpus/values", "", "W-MSG-UNDECLARED", "shop@store::Item"},
      {"tests/corpus/overloads", "", "W-MSG-UNDECLARED", "shop@catalogue"},
      {"tests/corpus/levels", "", "W-MSG-UNDECLARED", "shop@shell"},
      {"tests/corpus/levels", "", "W-MESSAGE-NO-OPERATION", "shop@sales"},
      {"",
       "package p {\n  module m {\n    class Board {\n      + key(a: int) -> int\n    }\n"
       "    function caller() -> int\n    sequence caller {\n      -> Board::key(1)\n    }\n  }\n}\n",
       "W-MSG-NOT-STATIC", "p@m::Board::key"},
      {"",
       "package app {\n  module tasks {\n    module rows {\n      function gather(x: int) -> int\n    }\n  }\n"
       "  module commands {\n    module inspect {\n      function listing(x: int) -> int\n"
       "      sequence listing {\n        -> rows::gather(x)\n      }\n    }\n  }\n}\n",
       "W-MSG-UNRESOLVED", "app@tasks::rows"},
      {"tests/corpus/stories", "", "E-STORY-NO-SENDER", "REQ-00001-1"},
      {"tests/corpus/stories", "", "E-STORY-NO-RECEIVER", ""},  // its requirement is declared in argos: expected
      {"tests/corpus/behaviour", "", "W-ACTION-UNDECLARED", "ds@ds::Checker"},
      {"tests/corpus/diag", "", "W-EVENT-UNDECLARED", "ds@lsp::LspClient"},
      {"tests/corpus/values", "", "W-ARG-TYPE", "shop@store::Price"},
      {"tests/corpus/scenarios", "", "W-RETURN-TYPE", "bank@core::Vault"},
  });
}

/// A structure's findings bind the other entities their message names: each entity of an inheritance, a refines or a
/// composition cycle, the end of a link of the wrong
/// kind, a template's argument and the bound it does not meet, the revision the workspace declares, the private member a public one shows,
/// the requirement a piece satisfies outside its home and that home. The boxes around the subject are never bound, nor what the design does
/// not declare (DS-1121, family 2).
TEST(TestFindingsBindWhatTheyName, AStructuresFindingsBindWhatTheyName) {
  bindsWhatItNames({
      {"tests/corpus/audit", "", "E-INHERITANCE-CYCLE", "e50shop@store::B"},  // generated by driftdomain (its dscycles)
      {"tests/corpus/audit", "", "E-REFINES-CYCLE", "SREQ-50001-1"},          // the same generated walk
      {"tests/corpus/audit", "", "E-OWNERSHIP-CYCLE", "e50shop@store::Cart"},
      {"tests/corpus/audit", "", "E-RELATION-KIND", "UC-01501-1"},
      {"tests/corpus/static", "", "E-TEMPLATE-BOUND", "ds@ds::Entity"},
      {"tests/corpus/artefacts", "", "W-REVISION-DRIFT", "SREQ-00001-2"},
      {"tests/corpus/visibility", "", "W-PRIVATE-LEAK", "shop@store@stock::Helper"},
      {"tests/corpus/diag", "", "W-SATISFIES-OUTSIDE-HOME", "DS-0002-0"},
      // a base nobody declares is expected: nothing to bind (a declared one of another kind is E-RELATION-KIND's)
      {"tests/probes/probe-cycles", "", "W-USECASE-UNDECLARED", ""},
  });
}

/// A contract's findings bind what their message names besides their subject: the operation, interface and class a
/// call goes to or around, both outcomes and the failure they end, the scenario a trace or a name reads, the operation
/// a method answers, the use case a signature or a scenario is held to, and the boxes, operation and behaviour below a
/// level's crossing (DS-1121, family 3).
TEST(TestFindingsBindWhatTheyName, AContractsFindingsBindWhatTheyName) {
  bindsWhatItNames({
      {"tests/corpus/levels", "", "W-CONSUMES-UNDECLARED", "shop@warehouse@counter"},
      {"",
       "package p {\n  interface engine {\n    kind: library\n    operation check(text: string) -> string\n  }\n"
       "  sequence engine::check {\n    local api: core::Api\n    -> api.check(text) -> json\n    return json\n  }\n"
       "  module core {\n    class Api {\n      @interface engine\n      + check(text: string) -> string\n    }\n  }\n}\n"
       "package q {\n  module face {\n    function check(text: string) -> string\n    sequence check {\n"
       "      local api: p@core::Api\n      -> api.check(text) -> json\n      return json\n    }\n  }\n}\n",
       "W-CONSUMES-BYPASS", "p@engine"},
      {"tests/corpus/failures", "", "W-OUTCOME-FAILURE-TWICE", "UC-00005-1::late"},
      {"tests/corpus/interfaces", "", "W-OUTCOME-MISMATCH", "shop@shell::price::sequence"},
      {"tests/corpus/audit", "", "W-INTERFACE-SIGNATURE", "e10zoo@keeper::feed"},
      {"",
       "package p {\n  usecase UC-00001-1 greet(name: string) -> int {\n    title: Greet by name\n"
       "    outcome default: a greeting\n    outcome empty-name: nobody is greeted\n  }\n"
       "  interface shell {\n    kind: cli\n    operation greet(name: string) -> string : UC-00001-1\n  }\n"
       "  sequence shell::greet {\n    return 0\n  }\n  sequence shell::greet / empty-name {\n    return 2\n  }\n"
       "  sequence shell::greet / lost {\n    return 3\n  }\n}\n",
       "W-USECASE-SIGNATURE", "UC-00001-1"},
      {"",
       "package p {\n  usecase UC-00001-1 greet(name: string) -> int {\n    title: Greet by name\n"
       "    outcome default: a greeting\n    outcome empty-name: nobody is greeted\n  }\n"
       "  interface shell {\n    kind: cli\n    operation greet(name: string) -> string : UC-00001-1\n  }\n"
       "  sequence shell::greet {\n    return 0\n  }\n  sequence shell::greet / empty-name {\n    return 2\n  }\n"
       "  sequence shell::greet / lost {\n    return 3\n  }\n}\n",
       "W-SCENARIO-NO-OUTCOME", "p@shell::greet::sequence/lost"},
      {"tests/corpus/branches", "", "W-SCENARIO-TWICE", "bank@core::Desk::close::sequence/idle"},
      {"tests/corpus/levels", "", "W-LEVEL-NOT-BELOW", "shop@sales"},  // coverage: the sender is not all written below
      {"tests/corpus/levels", "", "W-LEVEL-ORDER", "shop@shell::restock"},
      {"tests/corpus/levels", "", "W-LEVEL-NO-CROSSING", "shop@bank@gateway::pay"},
  });
}

/// A rule's, a walkthrough's and a machine's findings bind what their message names besides their subject: the
/// definition a rule applies, what breaks a rule, the behaviour or diagram a scenario is asked of, what a step lights
/// or points at, the attribute a machine's rule reads, the machine and operation a call misfits, and
/// nothing for what names only a machine's states, which are no entities (DS-1121, family 4).
TEST(TestFindingsBindWhatTheyName, ARulesAndAMachinesFindingsBindWhatTheyName) {
  bindsWhatItNames({
      {"",
       "package p {\n  requirement REQ-00001-1: The core shall not depend on render\n  module core {\n"
       "    class Model { }\n    definition depends(a, b) {\n      if m in a, m owns b\n    }\n"
       "    rule wrong {\n      @requirement REQ-00001-1\n      for class c in p@core\n      holds depends(c)\n    }\n  }\n}\n",
       "E-RULE-ARITY", "p@core::depends"},
      {"tests/corpus/audit", "", "E-RULE-BROKEN", "e60shop@web::Page"},
      {"tests/corpus/branches", "", "W-SCENARIO-UNDECLARED", "bank@core::Desk::withdraw::sequence"},
      {"tests/probes/probe-walk-table", "", "W-WALK-NOT-SHOWN", "diagram:TB_Order"},
      {"",
       "package shop {\n  module desk {\n    class Desk {\n      + sell(item: string) -> int\n    }\n  }\n}\n"
       "diagram CL_Shop {\n  kind: class\n  include: shop@*\n}\n"
       "diagram WALK_Shop {\n  kind: walkthrough\n  step Pointing away {\n    show: CL_Shop\n"
       "    focus: shop@desk::Desk::sell\n    at: shop@desk::Desk\n    text: It points at the class.\n  }\n}\n",
       "W-WALK-AT", "shop@desk::Desk"},
      {"tests/corpus/states", "", "W-STATE-VALUE", "shop@faults::Door::lever"},
      {"tests/corpus/groups", "", "W-STATE-ORDER", "shop@store::Order::state"},
      // a state is a name of its machine, no entity: what names only states and the class around binds nothing
      {"tests/corpus/states", "", "W-STATE-IMPOSSIBLE", ""},
      {"tests/corpus/states", "", "W-STATE-OVERLAP", ""},
      {"tests/corpus/states", "", "W-STATE-UNREACHABLE", ""},
      {"tests/corpus/states", "", "W-STATE-LEAVES-FINAL", ""},
  });
}

}  // namespace
