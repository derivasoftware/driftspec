#include <gtest/gtest.h>

#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/axis/Cut.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/SequenceBuilder.hpp"

namespace {

/// What a sequence diagram is built of (DS-369): one lifeline per key, whatever asks for it, and the messages it emits.
class TestSequenceBuilder : public ::testing::Test {
 protected:
  /// The diagram `name` of tests/corpus/`corpus`, its model read and checked.
  const drift::ds::model::Entity& diagram(const std::string& corpus, const std::string& name) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus)) binder.bind(f);
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    return *model.find("diagram:" + name);
  }

  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestSequenceBuilder, ALifelineIsMadeOnceForItsKey) {
  const drift::ds::model::Entity& seq = diagram("behaviour", "SEQ_Run");
  const drift::ds::axis::Cut cut(model, metamodel, seq);
  drift::ds::render::SequenceBuilder builder(model, cut);
  EXPECT_EQ(builder.lifeline("caller", "caller", "actor"), "caller");
  EXPECT_EQ(builder.lifeline("caller", "someone else", "participant"), "caller");
  ASSERT_EQ(builder.nodes.size(), 1u);
  EXPECT_EQ(builder.nodes[0].label, "caller");  // the first asking names it
  EXPECT_EQ(builder.shortName("ds@ds::Checker::run"), "run");
  EXPECT_EQ(builder.shortName("run"), "run");
}

TEST_F(TestSequenceBuilder, AParticipantNamedAsItsTypeSaysItOnceAndOtherwiseBoth) {
  const drift::ds::model::Entity& seq = diagram("behaviour", "SEQ_Run");
  const drift::ds::axis::Cut cut(model, metamodel, seq);
  drift::ds::render::SequenceBuilder builder(model, cut);
  EXPECT_EQ(builder.lineOf("ds@ds::Model", "model", "ds@ds::Checker::run"), "ds@ds::Model|model");
  EXPECT_EQ(builder.nodes[0].label, "model: Model");
  EXPECT_EQ(builder.lineOf("ds@ds::Model", "Model", "ds@ds::Checker::run"), "ds@ds::Model|Model");
  EXPECT_EQ(builder.nodes[1].label, "Model");
  EXPECT_EQ(builder.closedAround("ds@ds::Model"), "");  // no cut written: no box is closed
}
}  // namespace
