#include <gtest/gtest.h>

#include <memory>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/BindContext.hpp"
#include "drift/ds/bind/Dispatch.hpp"
#include "drift/ds/bind/Fragment.hpp"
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
  drift::ds::model::Entity e;
  e.id = "p";
  inner.declare(e);  // written through the inner place into the model and the notes it was given
  EXPECT_NE(model.find("p"), nullptr);
  inner.noteMessage({});
  EXPECT_EQ(notes.messages.size(), 1u);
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

/// With a fragment to record into (DS-1255): each write kept in order, and each entity read or written kept as the
/// model held it before the file touched it, its own writes after that not taken for what it found.
TEST(TestBindContext, ItRecordsWhatItWritesAndWhatItFoundFirst) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::core::parse::ParsedFile file = parser.parseText("a.ds", "package p {\n}\n");
  const drift::core::parse::TreeReader reader(file);
  const drift::ds::bind::Dispatch dispatch(parser.language(), {});
  drift::ds::model::Entity shop;
  shop.id = "shop";
  model.declare(shop);  // what another file bound before
  drift::ds::bind::Fragment fragment(file, std::make_shared<drift::ds::model::Names>());
  const drift::ds::bind::BindContext ctx{model, notes, reader, metamodel, dispatch, "", "", &fragment};
  EXPECT_NE(ctx.find("shop"), nullptr);
  drift::ds::model::Entity p;
  p.id = "p";
  ctx.declare(p);
  ctx.annotate("p", "language", "cpp");
  // written again into a model that holds what the file found, the fragment writes the same
  drift::ds::model::Model again{metamodel};
  again.declare(shop);
  drift::ds::bind::Notes againNotes;
  ASSERT_TRUE(fragment.holds(file, again));
  fragment.replay(again, againNotes);
  ASSERT_NE(again.find("p"), nullptr);
  EXPECT_EQ(again.find("p")->fingerprint(), model.find("p")->fingerprint());
  // a model where what it found is not as it was: it does not hold
  drift::ds::model::Model other{metamodel};
  EXPECT_FALSE(fragment.holds(file, other)) << "it found shop declared";
}

}  // namespace
