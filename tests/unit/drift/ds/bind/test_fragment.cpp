#include <gtest/gtest.h>

#include "drift/ds/bind/Fragment.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A file's fragment (DS-1255): its writes again in their order, into the model and the notes.
TEST(TestFragment, ItWritesAgainWhatTheFileWroteInItsOrder) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::bind::Fragment fragment("text");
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
  ASSERT_TRUE(fragment.holds("text", model));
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

/// It holds where the text is the same and every entity it touched is as it found it: none, or the same.
TEST(TestFragment, ItHoldsOnlyWhereTheTextAndWhatItFoundAreTheSame) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Entity shop;
  shop.id = "shop";
  shop.fields["language"] = "cpp";
  drift::ds::bind::Fragment fragment("text");
  fragment.touched("shop", &shop);
  fragment.touched("new", nullptr);
  fragment.touched("shop", nullptr);  // touched again after the file wrote it: what it found first stays
  drift::ds::model::Model model{metamodel};
  model.declare(shop);
  EXPECT_TRUE(fragment.holds("text", model));
  EXPECT_FALSE(fragment.holds("other text", model));
  model.annotate("shop", "language", "go");
  EXPECT_FALSE(fragment.holds("text", model));
  drift::ds::model::Model none{metamodel};
  EXPECT_FALSE(fragment.holds("text", none));
  drift::ds::model::Model more{metamodel};
  more.declare(shop);
  drift::ds::model::Entity declaredSince;
  declaredSince.id = "new";
  more.declare(declaredSince);
  EXPECT_FALSE(fragment.holds("text", more));
}

}  // namespace
