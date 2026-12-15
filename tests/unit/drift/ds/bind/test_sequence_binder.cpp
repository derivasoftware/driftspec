#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "drift/ds/bind/AnnotationBinder.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/ClassBinder.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/ExtensionBinder.hpp"
#include "drift/ds/bind/FieldBinder.hpp"
#include "drift/ds/bind/MemberBinder.hpp"
#include "drift/ds/bind/MemberBodyBinder.hpp"
#include "drift/ds/bind/ModuleBinder.hpp"
#include "drift/ds/bind/PackageBinder.hpp"
#include "drift/ds/bind/SequenceBinder.hpp"
#include "drift/ds/bind/SignatureBinder.hpp"
#include "drift/ds/bind/TypeBinder.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A sequence (DS-356): the behaviour of an operation, its messages kept for the checker.
class TestSequenceBinder : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::ds::bind::FieldBinder fields{};
  const drift::ds::bind::AnnotationBinder annotations{};
  const drift::ds::bind::ExtensionBinder extensions{annotations};
  const drift::ds::bind::TypeBinder types{};
  const drift::ds::bind::SignatureBinder signatures{types};
  const drift::ds::bind::PackageBinder packages{fields, annotations};
  const drift::ds::bind::ModuleBinder modules{fields, annotations};
  const drift::ds::bind::MemberBodyBinder bodies{fields, annotations};
  const drift::ds::bind::MemberBinder members{types, signatures, bodies};
  const drift::ds::bind::ClassBinder classes{fields, annotations, extensions, members};
  const drift::ds::bind::SequenceBinder sequences{fields, annotations, types};
  const drift::ds::bind::Dispatch dispatch{parser.language(), {&packages, &modules, &classes, &sequences}};
};

TEST_F(TestSequenceBinder, ItTakesSequences) { EXPECT_EQ(sequences.kinds(), std::vector<std::string>{"sequence"}); }

TEST_F(TestSequenceBinder, ASequenceIsTheBehaviourOfItsOperationWithItsMessages) {
  const drift::core::parse::ParsedFile file = parser.parseText("a.ds",
                                                               "package shop {\n"
                                                               "  module till {\n"
                                                               "    class Stock { + take() -> none }\n"
                                                               "    class Till {\n"
                                                               "      - stock: Stock\n"
                                                               "      + sell() -> none\n"
                                                               "    }\n"
                                                               "    sequence Till::sell {\n"
                                                               "      self -> stock.take()\n"
                                                               "    }\n"
                                                               "  }\n"
                                                               "}\n");
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
  ctx.children(reader.root());
  ASSERT_NE(model.find("shop@till::Till::sell::sequence"), nullptr);
  ASSERT_EQ(notes.messages.size(), 1U);  // the message, for the checker to type
  EXPECT_EQ(notes.messages[0].op, "take");
}

// every name its locals' and participants' types write, declared or not, once each in the order written, a frame's
// local among them; a local nothing types adds none (DS-1174)
TEST_F(TestSequenceBinder, ASequenceKeepsTheTypeNamesItsLocalsAndParticipantsNameInTypes) {
  const drift::core::parse::ParsedFile file = parser.parseText("a.ds",
                                                               "package shop {\n"
                                                               "  module till {\n"
                                                               "    class Till { + sell() -> none }\n"
                                                               "    sequence Till::sell {\n"
                                                               "      local cache: dict[str, Till]\n"
                                                               "      participant store: Till\n"
                                                               "      alt it is cached / cached {\n"
                                                               "        local rows: list[dict]\n"
                                                               "      }\n"
                                                               "    }\n"
                                                               "  }\n"
                                                               "}\n");
  ASSERT_FALSE(file.hasSyntaxErrors) << file.errorDetail;
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
  ctx.children(reader.root());
  const drift::ds::model::Entity* sell = model.find("shop@till::Till::sell::sequence");
  ASSERT_NE(sell, nullptr);
  EXPECT_EQ(sell->field("types"), "dict, str, Till, list");
  EXPECT_EQ(sell->field("local.rows"), "list[dict]");  // each local kept as before
}

}  // namespace
