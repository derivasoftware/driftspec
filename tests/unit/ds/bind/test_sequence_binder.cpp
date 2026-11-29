#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/core/parse/TreeReader.hpp"
#include "ds/bind/AnnotationBinder.hpp"
#include "ds/bind/BindContext.hpp"
#include "ds/bind/ClassBinder.hpp"
#include "ds/bind/Dispatch.hpp"
#include "ds/bind/ExtensionBinder.hpp"
#include "ds/bind/FieldBinder.hpp"
#include "ds/bind/MemberBinder.hpp"
#include "ds/bind/MemberBodyBinder.hpp"
#include "ds/bind/ModuleBinder.hpp"
#include "ds/bind/PackageBinder.hpp"
#include "ds/bind/SequenceBinder.hpp"
#include "ds/bind/SignatureBinder.hpp"
#include "ds/bind/TypeBinder.hpp"
#include "ds/model/Metamodel.hpp"
#include "ds/model/Model.hpp"
#include "ds/parse/DriftSpecLanguage.hpp"

namespace {

/// A sequence (DS-356): the behaviour of an operation, its messages kept for the checker.
class TestSequenceBinder : public ::testing::Test {
 protected:
  const ds::model::Metamodel metamodel;
  ds::model::Model model{metamodel};
  ds::bind::Notes notes;
  drift::core::parse::Parser parser{ds::parse::DriftSpecLanguage::language()};
  const ds::bind::FieldBinder fields{};
  const ds::bind::AnnotationBinder annotations{};
  const ds::bind::ExtensionBinder extensions{annotations};
  const ds::bind::TypeBinder types{};
  const ds::bind::SignatureBinder signatures{types};
  const ds::bind::PackageBinder packages{fields, annotations};
  const ds::bind::ModuleBinder modules{fields, annotations};
  const ds::bind::MemberBodyBinder bodies{fields, annotations};
  const ds::bind::MemberBinder members{types, signatures, bodies};
  const ds::bind::ClassBinder classes{fields, annotations, extensions, members};
  const ds::bind::SequenceBinder sequences{fields, annotations, types};
  const ds::bind::Dispatch dispatch{parser.language(), {&packages, &modules, &classes, &sequences}};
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
  const ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
  ctx.children(reader.root());
  ASSERT_NE(model.find("shop@till::Till::sell::sequence"), nullptr);
  ASSERT_EQ(notes.messages.size(), 1U);  // the message, for the checker to type
  EXPECT_EQ(notes.messages[0].op, "take");
}

}  // namespace
