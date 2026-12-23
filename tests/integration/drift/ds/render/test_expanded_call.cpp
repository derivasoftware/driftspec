// @verifies VER-00037-9
#include <gtest/gtest.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// A call a sequence diagram expands is drawn with its callee's body in a frame that names it (DS-713), over inih's
/// SEQ_parse (ini_parse, depth *).
class TestExpandedCall : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  nlohmann::json doc;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/inih")) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_parse"));
  }

  const nlohmann::json* frame(const std::string& label) const {
    for (const auto& n : doc["nodes"])
      if (n["kind"] == "frame" && n["label"] == label) return &n;
    return nullptr;
  }
};

TEST_F(TestExpandedCall, AnExpandedCallsBodyIsAFrameThatNamesTheCallee) {
  const auto* file = frame("call ini_parse_file");
  ASSERT_NE(file, nullptr);
  EXPECT_EQ((*file)["classifier"], "call");
  const auto* stream = frame("call ini_parse_stream");
  ASSERT_NE(stream, nullptr);
  // ini_parse_stream's body lies inside ini_parse_file's, and the read error's opt after it, inside it too
  EXPECT_LT((*file)["span"][0].get<int>(), (*stream)["span"][0].get<int>());
  EXPECT_GT((*file)["span"][1].get<int>(), (*stream)["span"][1].get<int>());
  const auto* ferror = frame("opt ferror(file)");
  ASSERT_NE(ferror, nullptr);
  EXPECT_LE((*ferror)["span"][1].get<int>(), (*file)["span"][1].get<int>());
}

TEST_F(TestExpandedCall, TheCallFrameIsListedBeforeTheCalleesFramesSoItHoldsOneOverTheSameRows) {
  int call = -1, loop = -1, i = 0;
  for (const auto& n : doc["nodes"]) {
    if (n["kind"] == "frame" && n["label"] == "call ini_parse_stream") call = i;
    if (n["kind"] == "frame" && n["label"] == "loop each line the reader gives") loop = i;
    ++i;
  }
  ASSERT_GE(call, 0);
  ASSERT_GE(loop, 0);
  EXPECT_LT(call, loop);
}

/// A callee is expanded at its first call, and a later call says it is expanded above (DS-858): the second
/// call was drawn bare, with no frame and no mark. A call of itself still stops.
TEST(TestExpandedCallAgain, ALaterCallOfAnExpandedCalleeIsMarkedAsAbove) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package app {\n  module m {\n    class Store {\n      + save(n: int) -> int\n    }\n"
                               "    class Hub {\n      - store: Store\n      + twice() -> int\n      + helper(n: int) -> int\n"
                               "      + loop(n: int) -> int\n    }\n"
                               "    sequence Hub::helper {\n      self -> store.save(n) -> r\n      return r\n    }\n"
                               "    sequence Hub::loop {\n      -> loop(n) -> r\n      return r\n    }\n"
                               "    sequence Hub::twice {\n      -> helper(1) -> a\n      -> helper(2) -> b\n      -> loop(3) -> c\n"
                               "      return b\n    }\n  }\n}\n"
                               "diagram SEQ_Twice {\n  kind: sequence\n  include: app@m::Hub::twice\n  depth: *\n}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const auto doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Twice"));
  int helpers = 0, loops = 0, saves = 0;
  for (const auto& n : doc["nodes"]) {
    if (n["kind"] == "frame" && n["label"] == "call Hub::helper") ++helpers;
    if (n["kind"] == "frame" && n["label"] == "call Hub::loop") ++loops;
  }
  std::vector<std::string> labels;
  for (const auto& e : doc["edges"]) {
    labels.push_back(e.value("label", ""));
    if (e.value("label", "") == "save(n)") ++saves;
  }
  EXPECT_EQ(helpers, 1);  // expanded at its first call
  EXPECT_EQ(saves, 1);
  EXPECT_NE(std::find(labels.begin(), labels.end(), "helper(1)"), labels.end());
  EXPECT_NE(std::find(labels.begin(), labels.end(), "helper(2) (as above)"), labels.end());
  EXPECT_EQ(loops, 1);  // loop(3) expanded once; its call of itself is drawn and not expanded again
}

/// A chain where each level calls the next twice stays as small as its levels: 16 levels gave 2^16 copies.
TEST(TestExpandedCallAgain, DoubleCallsAtEveryLevelGrowWithTheLevelsNotTheirCopies) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  std::string text = "package app {\n  module m {\n    class Hub {\n";
  for (int i = 0; i <= 16; ++i) text += "      + f" + std::to_string(i) + "() -> int\n";
  text += "    }\n";
  for (int i = 0; i < 16; ++i)
    text += "    sequence Hub::f" + std::to_string(i) + " {\n      -> f" + std::to_string(i + 1) + "() -> a\n      -> f" +
            std::to_string(i + 1) + "() -> b\n      return b\n    }\n";
  text += "  }\n}\ndiagram SEQ_Deep {\n  kind: sequence\n  include: app@m::Hub::f0\n  depth: *\n}\n";
  binder.bind(parser.parseText("a.ds", text));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const auto doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Deep"));
  EXPECT_LT(doc["edges"].size(), 200u) << "each level is drawn once, with a later call marked";
}

/// Each subject is drawn whole: a callee expanded under one subject is expanded again under the next, not marked as
/// above a drawing it is not in (DS-858; tests/corpus/behaviour SEQ_Modules lost a loop this way).
TEST(TestExpandedCallAgain, ACalleeIsExpandedUnderEachSubjectThatCallsIt) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  drift::ds::bind::Binder binder(model, metamodel);
  binder.bind(parser.parseText("a.ds",
                               "package app {\n  module m {\n    class Store {\n      + save(n: int) -> int\n    }\n"
                               "    class Hub {\n      - store: Store\n      + one() -> int\n      + two() -> int\n"
                               "      + helper(n: int) -> int\n    }\n"
                               "    sequence Hub::helper {\n      self -> store.save(n) -> r\n      return r\n    }\n"
                               "    sequence Hub::one {\n      -> helper(1) -> a\n      return a\n    }\n"
                               "    sequence Hub::two {\n      -> helper(2) -> b\n      return b\n    }\n  }\n}\n"
                               "diagram SEQ_Both {\n  kind: sequence\n  include: app@m::Hub::one, app@m::Hub::two\n  depth: *\n}\n"));
  drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
  const auto doc = nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:SEQ_Both"));
  int helpers = 0, marked = 0;
  for (const auto& n : doc["nodes"])
    if (n["kind"] == "frame" && n["label"] == "call Hub::helper") ++helpers;
  for (const auto& e : doc["edges"])
    if (e.value("label", "").find("(as above)") != std::string::npos) ++marked;
  EXPECT_EQ(helpers, 2);
  EXPECT_EQ(marked, 0);
}

// DS-895: a call was taken off the calls being drawn by another name than it was put on with, so one stayed on. The
// subject's last return then read as a nested one's, and its answer came back to the caller twice: "return error",
// then "error".
TEST_F(TestExpandedCall, TheSubjectsAnswerComesBackToTheCallerOnce) {
  std::string caller;
  for (const auto& e : doc["edges"])
    if (e.value("label", "").rfind("ini_parse(", 0) == 0) caller = e.value("from", "");
  ASSERT_FALSE(caller.empty()) << "the call of ini_parse is drawn from its caller";
  std::vector<std::string> answers;
  for (const auto& e : doc["edges"]) {
    const std::string label = e.value("label", "");
    if (e.value("to", "") == caller && label.size() >= 5 && label.compare(label.size() - 5, 5, "error") == 0) answers.push_back(label);
  }
  EXPECT_EQ(answers, std::vector<std::string>{"error"});
}

}  // namespace
