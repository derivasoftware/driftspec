// else if is the nested form, exactly (DS-582): generated sequences, each written with else if and with an alt inside every
// else, give the same paths, findings, coverage, failures and behaviours. The frames' own identities are what differs.
// @verifies VER-00810-1
#include <gtest/gtest.h>

#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <random>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

struct Step;
struct Side {
  std::string scenario;
  bool says = true;  // whether it has a condition: alt { and else if { may have none
  std::vector<Step> steps;
};
/// A step of a generated sequence: a line of its own, a loop or an opt around steps, or a chain of branches.
struct Step {
  std::string line;         // "" when it is a frame
  std::string frame;        // loop, opt, alt
  std::vector<Side> sides;  // one for a loop or an opt
  bool plainElse = false;   // an alt's last side has no condition
};

/// Random behaviours, seeded; the scenarios they name are gathered so every path can be asked for.
class Generated {
 public:
  explicit Generated(unsigned seed) : random_(seed) {}
  std::vector<Step> steps(int depth) {
    std::vector<Step> out;
    for (int n = pick(4); n > 0; --n) out.push_back(step(depth));
    return out;
  }
  const std::set<std::string>& scenarios() const { return scenarios_; }
  int pick(int below) { return static_cast<int>(random_() % static_cast<unsigned>(below)); }

 private:
  Step step(int depth) {
    static const char* const lines[] = {"-> a() -> r",         "-> b(x) -> r",         "-> c()",          "-> b() -> r",
                                        "self -> order.pay()", "self -> order.ship()", "return 1",        "fail Boom",
                                        "fail Other",          "self -> z.hit()",      "self -> z.hop()", "self -> y.stop()"};
    const int kind = depth == 0 ? 0 : pick(6);
    Step s;
    if (kind < 2) {
      s.line = lines[pick(12)];
      return s;
    }
    s.frame = kind == 2 ? "loop" : kind == 3 ? "opt" : "alt";
    const int count = s.frame == "alt" ? 1 + pick(5) : 1;
    for (int i = 0; i < count; ++i) s.sides.push_back({name(), pick(4) > 0, steps(depth - 1)});
    s.plainElse = count > 1 && pick(2) == 0;
    return s;
  }
  std::string name() {
    if (pick(3) > 0) return "";
    const std::string n = "s" + std::to_string(pick(6));  // a few names, so some are named twice and some asked for in vain
    scenarios_.insert(n);
    return n;
  }
  std::mt19937 random_;
  std::set<std::string> scenarios_;
};

std::string scenario(const Side& s) { return s.scenario.empty() ? "" : " / " + s.scenario; }

// what decides a branch, or nothing: alt { and else if { may say none
std::string condition(const Step& s, size_t at) { return s.sides[at].says ? " case " + std::to_string(at) : ""; }

std::string written(const std::vector<Step>& steps, bool nested);

// the sides from `at` on, as one chain or as an alt inside each else
std::string alt(const Step& s, size_t at, bool nested) {
  std::string out = "alt" + condition(s, at) + scenario(s.sides[at]) + " {\n" + written(s.sides[at].steps, nested) + "}";
  for (size_t i = at + 1; i < s.sides.size(); ++i) {
    const bool last = i + 1 == s.sides.size() && s.plainElse;
    if (!last && nested) return out + " else {\n" + alt(s, i, nested) + "\n}";
    out += last ? " else" + scenario(s.sides[i]) : " else if" + condition(s, i) + scenario(s.sides[i]);
    out += " {\n" + written(s.sides[i].steps, nested) + "}";
  }
  return out;
}

std::string written(const std::vector<Step>& steps, bool nested) {
  std::string out;
  for (const Step& s : steps) {
    if (s.frame.empty())
      out += s.line + "\n";
    else if (s.frame == "alt")
      out += alt(s, 0, nested) + "\n";
    else
      out += s.frame + " it goes on" + scenario(s.sides[0]) + " {\n" + written(s.sides[0].steps, nested) + "}\n";
  }
  return out;
}

std::string design(const std::vector<Step>& steps, bool nested) {
  return "package p {\n  usecase UC-00001-1 go(x: int) -> int {\n    title: Go\n    status: draft\n    outcome default: done\n"
         "    outcome s0: zero\n    outcome s1 fails Boom: one\n  }\n"
         "  sequence UC-00001-1 {\n    -> shell.go(x)\n    shell -> n.hit()\n    shell -> o.stop()\n    shell -> n.hop()\n    m -> "
         "o.stop()\n    return 0\n  }\n"
         "  module n {\n    class Z {\n      + hit() -> void\n      + hop() -> void\n    }\n  }\n  module o {\n    class Y {\n      + "
         "stop() -> void\n    }\n  }\n"
         "  interface shell {\n    kind: cli\n    operation go(x: int) -> int : UC-00001-1 {\n      command: p <x>\n"
         "      exit 0: default\n      exit 1: s0\n      exit 2: s1\n    }\n  }\n"
         "  sequence shell::go {\n    local w: m::W\n    local order: m::Order\n    local z: n::Z\n    local y: o::Y\n" +
         written(steps, nested) +
         "    self -> w.f(x) -> r\n    return 0\n  }\n"
         "  module m {\n    class Order {\n      + pay() -> void\n      + ship() -> void\n    }\n"
         "    state Order {\n      initial Open\n      final Shipped\n      Open -> Paid on pay\n      Paid -> Shipped on ship\n    }\n"
         "    class W {\n      + f(x: int) -> int fails Boom\n      + a() -> int fails Other\n      + b(x: int) -> int\n      + c() -> "
         "void\n    }\n"
         "    sequence W::f {\n    local order: Order\n    local z: n::Z\n    local y: o::Y\n" +
         written(steps, nested) + "return 0\n}\n  }\n}\n";
}

/// What a design answers that must not depend on how its choices are written.
struct Answers {
  std::map<std::string, std::string> of;
};

Answers answers(const std::string& text, const std::set<std::string>& scenarios, const drift::ds::model::Metamodel& metamodel) {
  const drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(metamodel, {{"a.ds", text}});
  Answers out;
  std::multiset<std::string> findings;
  const nlohmann::json report = nlohmann::json::parse(ws.report());
  for (const auto& f : report.at("findings")) findings.insert(f.at("code").get<std::string>() + " " + f.at("message").get<std::string>());
  for (const auto& f : findings) out.of["findings"] += f + "\n";
  std::vector<std::string> paths(scenarios.begin(), scenarios.end());
  paths.push_back("");
  paths.push_back("nobody");
  for (const std::string sequence : {"p@m::W::f::sequence", "p@shell::go::sequence"}) {
    for (const auto& path : paths) out.of["steps of " + sequence + " / " + path] = ws.steps(sequence, path);
    for (const auto& path : paths) out.of["walk of " + sequence + " / " + path] = ws.walk(sequence, path, 3);
  }
  // frames count and where a step sits are the form's own; what is asked of the operations is not
  const std::regex frame("::f[0-9]+(::b[0-9]+)?");
  out.of["coverage"] = std::regex_replace(ws.ask("coverage", ""), std::regex("\"line\":[0-9]+"), "");
  for (const std::string subject : {"p@m::W::f", "p@shell::go"})
    out.of["failures of " + subject] =
        std::regex_replace(std::regex_replace(ws.ask("failures", subject), std::regex("\"line\":[0-9]+"), ""), frame, "::frame");
  out.of["behaviours"] = std::regex_replace(ws.ask("behaviours", "p@m::W"), std::regex("\"line\":[0-9]+"), "");
  return out;
}

}  // namespace

/// Holds the two written forms of one behaviour to the same answers.
class TestElseIfIsNested : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
};

TEST_F(TestElseIfIsNested, GeneratedSequencesAnswerTheSameInBothForms) {
  int chains = 0, compared = 0;
  std::set<std::string> codes;
  for (unsigned seed = 1; seed <= 150; ++seed) {
    Generated made(seed);
    const std::vector<Step> steps = made.steps(3);
    const std::string flat = design(steps, false), nested = design(steps, true);
    if (flat == nested) continue;
    ++chains;
    Answers a = answers(flat, made.scenarios(), metamodel);
    const Answers b = answers(nested, made.scenarios(), metamodel);
    ASSERT_EQ(a.of.count("findings"), b.of.count("findings")) << "seed " << seed << "\n" << flat;
    for (const auto& [what, answer] : b.of) {
      ASSERT_EQ(a.of.at(what), answer) << "seed " << seed << ": " << what << "\n" << flat << "\n--- nested\n" << nested;
      ++compared;
    }
    ASSERT_EQ(a.of["findings"].find("E-SYNTAX"), std::string::npos) << "seed " << seed << "\n" << flat;
    for (const char* code : {"W-SCENARIO-TWICE", "E-MSG-ARITY", "W-FAILURE-UNDECLARED", "W-LEVEL-NO-CROSSING", "W-LEVEL-ORDER", "W-STATE"})
      if (a.of.count("findings") && a.of.at("findings").find(code) != std::string::npos) codes.insert(code);
  }
  EXPECT_GT(chains, 50);
  std::string reached;
  for (const auto& c : codes) reached += c + " ";
  for (const char* code : {"W-SCENARIO-TWICE", "W-FAILURE-UNDECLARED", "W-LEVEL-NO-CROSSING"})
    EXPECT_TRUE(codes.count(code)) << code << " is never reached: " << reached;
  RecordProperty("chains", chains);
  RecordProperty("compared", compared);
  std::cout << chains << " designs with a chain, " << compared << " answers compared\n";
}

// the reviewer's case: an else if with no condition is not a plain else, so none of the branches may happen
TEST_F(TestElseIfIsNested, AnElseIfWithNoConditionIsNotAPlainElse) {
  const auto order = [this](const std::string& branches) {
    const auto ws = drift::ds::api::Workspace::madeFor(
        metamodel,
        {{"a.ds",
          "package p {\n  module m {\n    class Order {\n      + pay() -> void\n      + ship() -> void\n      + cancel() -> void\n    }\n"
          "    state Order {\n      initial Open\n      Open -> Paid on pay\n      Paid -> Shipped on ship\n      Paid -> Gone on cancel\n "
          "   }\n"
          "    function f() -> void\n    sequence f {\n      local o: Order\n      self -> o.pay()\n" +
              branches + "      self -> o.cancel()\n    }\n  }\n}\n"}});
    return ws.report().find("W-STATE-ORDER") != std::string::npos;
  };
  const std::string ship = " {\n self -> o.ship()\n }";
  EXPECT_FALSE(order("alt a" + ship + " else if" + ship + "\n"));
  EXPECT_FALSE(order("alt a" + ship + " else {\n alt" + ship + "\n }\n"));
  EXPECT_TRUE(order("alt a" + ship + " else" + ship + "\n"));  // a plain else: one of the two happens
}
