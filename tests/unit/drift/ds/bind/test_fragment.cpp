#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Fragment.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

drift::core::parse::ParsedFile parsed(const std::string& text) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  return parser.parseText("a.ds", text);
}

/// A file's fragment (DS-1255): its writes again in their order, into the model and the notes.
TEST(TestFragment, ItWritesAgainWhatTheFileWroteInItsOrder) {
  const drift::ds::model::Metamodel metamodel;
  const drift::core::parse::ParsedFile file = parsed("package a {\n}\n");
  drift::ds::bind::Fragment fragment(file, std::make_shared<drift::ds::model::Names>());
  drift::ds::model::Entity a;
  a.id = "a";
  drift::ds::model::Entity b;
  b.id = "b";
  fragment.touched("a", nullptr);
  fragment.declared(a);
  fragment.touched("b", nullptr);
  fragment.declared(b);
  fragment.annotated("a", "language", "cpp");
  fragment.addedUp("a", "language", "go");
  drift::ds::model::Entity later;
  later.id = "b";
  later.fields["title"] = "B";
  fragment.refined(later);
  fragment.related({"contains", "a", "b", {}, ""});
  fragment.reported(metamodel.finding(drift::ds::model::Code::E_SYNTAX, "said", {"a.ds", 1, 1}));
  fragment.stated("a", {});
  fragment.referredUnread("other");
  fragment.satisfiedUnread("REQ-00001-1");
  fragment.notedReference({});
  fragment.notedMessage({});
  fragment.notedEvent({});
  drift::ds::model::Model model{metamodel};
  drift::ds::bind::Notes notes;
  ASSERT_TRUE(fragment.holds(file, model));
  fragment.replay(model, notes);
  EXPECT_EQ(model.find("a")->field("language"), "cpp, go");
  EXPECT_EQ(model.find("b")->field("title"), "B");
  const auto relations = model.index().all();
  ASSERT_EQ(relations.size(), 1u);
  EXPECT_EQ(relations[0].to, "b");
  ASSERT_EQ(model.findings().size(), 1u);
  EXPECT_EQ(model.findings()[0].message, "said");
  EXPECT_EQ(model.formulas().count("a"), 1u);
  EXPECT_EQ(model.unread().count("other"), 1u);
  EXPECT_EQ(model.satisfiedUnread().count("REQ-00001-1"), 1u);
  EXPECT_EQ(notes.references.size(), 1u);
  EXPECT_EQ(notes.messages.size(), 1u);
  EXPECT_EQ(notes.events.size(), 1u);
}

/// It holds where the file is the same parsed tree and every entity it touched is as it found it: none, or the same.
/// The same text parsed again is another tree: not taken for the same file.
TEST(TestFragment, ItHoldsOnlyWhereTheTextAndWhatItFoundAreTheSame) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Entity shop;
  shop.id = "shop";
  shop.fields["language"] = "cpp";
  const drift::core::parse::ParsedFile file = parsed("package shop {\n}\n");
  drift::ds::bind::Fragment fragment(file, std::make_shared<drift::ds::model::Names>());
  fragment.touched("shop", &shop);
  fragment.touched("new", nullptr);
  fragment.touched("shop", nullptr);  // touched again after the file wrote it: what it found first stays
  drift::ds::model::Model model{metamodel};
  model.declare(shop);
  EXPECT_TRUE(fragment.holds(file, model));
  const drift::core::parse::ParsedFile kept = file;  // a workspace keeping the file: its tree is shared
  EXPECT_TRUE(fragment.holds(kept, model));
  EXPECT_FALSE(fragment.holds(parsed("package shop {\n}\n"), model)) << "parsed again: another tree";
  model.annotate("shop", "language", "go");
  EXPECT_FALSE(fragment.holds(file, model));
  drift::ds::model::Model none{metamodel};
  EXPECT_FALSE(fragment.holds(file, none));
  drift::ds::model::Model more{metamodel};
  more.declare(shop);
  drift::ds::model::Entity declaredSince;
  declaredSince.id = "new";
  more.declare(declaredSince);
  EXPECT_FALSE(fragment.holds(file, more));
}

}  // namespace

namespace {

/// A tree no longer held by anyone is not the file's: its fragment does not hold, whatever is parsed at its place.
TEST(TestFragment, ATreeFreedIsNotTheFile) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Model model{metamodel};
  std::unique_ptr<drift::ds::bind::Fragment> fragment;
  {
    const drift::core::parse::ParsedFile gone = parsed("package a {\n}\n");
    fragment = std::make_unique<drift::ds::bind::Fragment>(gone, std::make_shared<drift::ds::model::Names>());
  }
  EXPECT_FALSE(fragment->holds(parsed("package a {\n}\n"), model));
}

}  // namespace
