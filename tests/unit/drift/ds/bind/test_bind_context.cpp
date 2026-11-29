#include <gtest/gtest.h>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

/// What binding one node is given (DS-354): the model and the notes it writes, the file's reader, the place it is in.
TEST(TestBindContext, AnInnerPlaceKeepsTheModelTheNotesAndTheReader) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::core::parse::ParsedFile file = parser.parseText("a.ds", "package p {\n}\n");
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::Dispatch dispatch(parser.language(), {});
  const drift::ds::bind::BindContext top{model, notes, reader, metamodel, dispatch, "", ""};
  const drift::ds::bind::BindContext inner = top.within("p@", "p");
  EXPECT_EQ(inner.scope, "p@");
  EXPECT_EQ(inner.owner, "p");
  EXPECT_EQ(&inner.model, &model);
  EXPECT_EQ(&inner.notes, &notes);
  EXPECT_EQ(&inner.reader, &reader);
  EXPECT_EQ(&inner.metamodel, &metamodel);
  EXPECT_EQ(&inner.dispatch, &dispatch);
}

TEST(TestBindContext, ANodeIsLocatedAsTheModelKeepsIt) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::core::parse::ParsedFile file = parser.parseText("a.ds", "package p {\n}\n");
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::Dispatch dispatch(parser.language(), {});
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", ""};
  const drift::core::finding::Location at = ctx.locationOf(reader.root());
  const drift::core::parse::Span span = reader.spanOf(reader.root());
  EXPECT_EQ(at.file, "a.ds");
  EXPECT_EQ(at.line, span.line);
  EXPECT_EQ(at.column, span.column);
  EXPECT_EQ(at.endLine, span.endLine);
  EXPECT_EQ(at.endColumn, span.endColumn);
}

}  // namespace
