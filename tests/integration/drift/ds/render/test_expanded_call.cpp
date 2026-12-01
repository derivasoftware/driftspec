#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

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

}  // namespace
