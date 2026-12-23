#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::ds::model::Entity;
using drift::ds::model::Kind;
using drift::ds::model::Model;
using drift::ds::model::Relation;

Entity entity(Kind kind, const std::string& id, const std::string& scope = "", bool expected = false) {
  Entity e;
  e.kind = kind;
  e.id = id;
  e.name = id.substr(id.find_last_of(":@") == std::string::npos ? 0 : id.find_last_of(":@") + 1);
  e.scope = scope;
  e.expected = expected;
  e.location = {"a.ds", 1, 1};
  return e;
}

/// The resolved workspace: one entity per identity, relations and findings (REQ-00001-1, REQ-00002-1).
class TestModel : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  Model model{metamodel};

  int findings(const std::string& code) const {
    int n = 0;
    for (const auto& f : model.findings()) n += f.code == code;
    return n;
  }
};

TEST_F(TestModel, ADeclarationTakesThePlaceOfTheExpectedNode) {
  model.declare(entity(Kind::Class, "p@m::A", "p@m", true));  // referenced first
  EXPECT_TRUE(model.find("p@m::A")->expected);
  model.declare(entity(Kind::Class, "p@m::A", "p@m", true));  // referenced again: still one node
  const Entity& declared = model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  EXPECT_FALSE(declared.expected);
  EXPECT_EQ(model.entities().size(), 1u);
  EXPECT_EQ(findings("E-DUPLICATE-IDENTITY"), 0);
}

TEST_F(TestModel, ASecondDeclarationIsReportedExceptForReopenableScopes) {
  model.declare(entity(Kind::Module, "p@m", "p@"));
  model.declare(entity(Kind::Module, "p@m", "p@"));  // a module reopens
  EXPECT_EQ(findings("E-DUPLICATE-IDENTITY"), 0);
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));  // a class does not
  EXPECT_EQ(findings("E-DUPLICATE-IDENTITY"), 1);
  EXPECT_NE(model.findings().back().message.find("first at a.ds:1"), std::string::npos);
}

TEST_F(TestModel, AReopenedBoxIsWhereTheDeclarationWithItsFieldsIs) {
  // DS-349: the box is located where it says something of itself, whichever of its files is read first
  Entity plain = entity(Kind::Module, "p@m", "p@");
  Entity said = entity(Kind::Module, "p@m", "p@");
  said.location = {"b.ds", 2, 3};
  said.fields["language"] = "python";
  model.declare(plain);
  model.relate({"contains", "p", "p@m", plain.location, ""});
  model.declare(said);
  EXPECT_EQ(model.find("p@m")->location.file, "b.ds");
  EXPECT_EQ(model.index().to("p@m").front().location.file, "b.ds");  // what holds it holds it there

  Model other{metamodel};
  other.declare(said);
  other.declare(plain);
  EXPECT_EQ(other.find("p@m")->location.file, "b.ds");

  Model neither{metamodel};  // nothing said in either: the first by path stays
  Entity second = entity(Kind::Module, "p@m", "p@");
  second.location = {"b.ds", 1, 1};
  neither.declare(entity(Kind::Module, "p@m", "p@"));
  neither.declare(second);
  EXPECT_EQ(neither.find("p@m")->location.file, "a.ds");
}

TEST_F(TestModel, AfterTheOrderEveryIndexedAnswerIsTheWholeListFiltered) {
  // the index follows the relations to their new places, by each end and by kind, not built again (DS-1234)
  model.declare(entity(Kind::Module, "p@m", "p@"));
  model.declare(entity(Kind::Class, "p@n", "p@"));
  model.relate({"contains", "p@n", "p@n::z", {"b.ds", 1, 1}, ""});
  model.relate({"uses", "p@n::z", "p@m::A", {"b.ds", 3, 1}, ""});
  model.relate({"contains", "p@m", "p@m::Z", {"c.ds", 1, 1}, ""});
  model.relate({"uses", "p@m::A", "p@n::z", {"a.ds", 4, 1}, ""});
  model.relate({"contains", "p@m", "p@m::A", {"a.ds", 2, 1}, ""});
  model.relate({"contains", "p@n", "p@n::a", {"b.ds", 2, 1}, ""});
  (void)model.index().children("p@m");  // the tree asked before the order, so it must follow it
  model.orderRelations();
  const std::vector<Relation> all = model.index().all();
  const auto said = [](const std::vector<Relation>& rs) {
    std::vector<std::string> out;
    for (const auto& r : rs) out.push_back(r.kind + " " + r.from + " " + r.to);
    return out;
  };
  for (const std::string id : {"p@m", "p@n", "p@m::A", "p@n::z", "p@m::Z", "p@n::a"}) {
    std::vector<Relation> from, to;
    for (const auto& r : all) {
      if (r.from == id) from.push_back(r);
      if (r.to == id) to.push_back(r);
    }
    EXPECT_EQ(said(model.index().from(id)), said(from)) << id;
    EXPECT_EQ(said(model.index().to(id)), said(to)) << id;
  }
  for (const std::string kind : {"contains", "uses"}) {
    std::vector<Relation> of;
    for (const auto& r : all)
      if (r.kind == kind) of.push_back(r);
    EXPECT_EQ(said(model.index().ofKind(kind)), said(of)) << kind;
  }
  const std::vector<std::string> held = {"p@m::A", "p@m::Z"};
  EXPECT_EQ(model.index().children("p@m"), held);
}

TEST_F(TestModel, RelationsAreOrderedBySourceKeepingWhatOneSourceStates) {
  // DS-349: the files' order decided a relation's place among another source's; what one source states keeps its order
  // p@n is a class, written in one place: its order stands; p@m is a module, reopened anywhere: by where it goes
  model.declare(entity(Kind::Module, "p@m", "p@"));
  model.declare(entity(Kind::Class, "p@n", "p@"));
  model.relate({"contains", "p@n", "p@n::z", {"b.ds", 1, 1}, ""});
  model.relate({"contains", "p@n", "p@n::a", {"b.ds", 2, 1}, ""});
  model.relate({"contains", "p@m", "p@m::Z", {"c.ds", 1, 1}, ""});
  model.relate({"contains", "p@m", "p@m::A", {"a.ds", 2, 1}, ""});
  model.orderRelations();
  const std::vector<Relation> all = model.index().all();
  ASSERT_EQ(all.size(), 4u);
  EXPECT_EQ(all[0].to, "p@m::A");
  EXPECT_EQ(all[1].to, "p@m::Z");
  EXPECT_EQ(all[2].to, "p@n::z");
  EXPECT_EQ(all[3].to, "p@n::a");
  EXPECT_EQ(model.index().from("p@m").front().to, "p@m::A");  // the index follows the new order
}

TEST_F(TestModel, ARenameCarriesMembersAndRelations) {
  model.declare(entity(Kind::Sequence, "p@m::run::sequence", "p@m"));
  model.declare(entity(Kind::Message, "p@m::run::sequence::m0", "p@m::run::sequence"));
  model.relate({"behaviour-of", "p@m::run::sequence", "p@m::A::run", {}, ""});
  ASSERT_TRUE(model.rename("p@m::run::sequence", "p@m::A::run::sequence"));
  EXPECT_EQ(model.find("p@m::run::sequence"), nullptr);
  ASSERT_NE(model.find("p@m::A::run::sequence::m0"), nullptr);
  EXPECT_EQ(model.find("p@m::A::run::sequence::m0")->scope, "p@m::A::run::sequence");
  EXPECT_EQ(model.index().all().front().from, "p@m::A::run::sequence");
  EXPECT_FALSE(model.rename("nobody", "x"));  // nothing to rename
}

TEST_F(TestModel, ARenameOntoADeclaredIdentityIsRefused) {
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  model.declare(entity(Kind::Class, "p@m::B", "p@m"));
  EXPECT_FALSE(model.rename("p@m::A", "p@m::B"));
  EXPECT_EQ(findings("E-DUPLICATE-IDENTITY"), 1);
  model.declare(entity(Kind::Class, "p@m::C", "p@m", true));  // an expected node gives way
  EXPECT_TRUE(model.rename("p@m::A", "p@m::C"));
  EXPECT_FALSE(model.find("p@m::C")->expected);
}

TEST_F(TestModel, ARelationTheMetamodelDoesNotDeclareIsRefused) {
  Model fresh{metamodel};
  EXPECT_THROW(fresh.relate({"depends-on", "p@m::A", "p@m::B", {}, ""}), std::logic_error);
  EXPECT_EQ(fresh.index().count(), 0u);
  fresh.relate({"uses", "p@m::A", "p@m::B", {}, ""});
  EXPECT_EQ(fresh.index().count(), 1u);
}

TEST_F(TestModel, WhatIsNotYetWrittenLeavesTheFindingsForTheCoverage) {
  // each made from its code, as every finding is (DS-379): a coverage code is born coverage
  model.report(metamodel.finding(drift::ds::model::Code::W_REQ_NO_VERIFICATION, "first", {"a.ds", 3, 1}));
  model.report(metamodel.finding(drift::ds::model::Code::E_DUPLICATE_IDENTITY, "kept", {"a.ds", 2, 1}));
  model.report(metamodel.finding(drift::ds::model::Code::W_MESSAGE_NO_OPERATION, "second", {"a.ds", 1, 1}));
  model.cover();
  ASSERT_EQ(model.findings().size(), 1u);
  EXPECT_EQ(model.findings().front().message, "kept");
  ASSERT_EQ(model.coverage().size(), 2u);  // in the order reported, each marked as coverage (DS-216)
  EXPECT_EQ(model.coverage()[0].message, "first");
  EXPECT_EQ(model.coverage()[0].severity, drift::ds::model::Severity::coverage);
  EXPECT_EQ(model.coverage()[1].message, "second");
}

TEST_F(TestModel, AFileThatDoesNotParseTakesTheFindingsThatOnlyEchoIt) {
  model.report({"E-SYNTAX", drift::ds::model::Severity::error, "the file does not parse", {"cut.ds", 4, 1}});
  model.report({"W-FIELD-UNKNOWN", drift::ds::model::Severity::warning, "in the cut file", {"cut.ds", 9, 1}});
  model.report({"W-REF-UNDECLARED", drift::ds::model::Severity::warning, "declared nowhere now", {"whole.ds", 2, 1}});
  model.report({"W-FIELD-UNKNOWN", drift::ds::model::Severity::warning, "in a whole file", {"whole.ds", 1, 1}});
  model.withdrawEchoes({});  // every file parses: nothing echoes
  EXPECT_EQ(model.findings().size(), 4u);
  model.withdrawEchoes({"cut.ds"});
  ASSERT_EQ(model.findings().size(), 2u);
  EXPECT_EQ(model.findings()[0].code, "E-SYNTAX");
  EXPECT_EQ(model.findings()[1].message, "in a whole file");
}

TEST_F(TestModel, TheFindingsAreSortedByFileThenLineAndKeepTheirOrderOnALine) {
  model.report({"W-B", drift::ds::model::Severity::warning, "b2", {"b.ds", 2, 1}});
  model.report({"W-A", drift::ds::model::Severity::warning, "a5 first", {"a.ds", 5, 9}});
  model.report({"W-A", drift::ds::model::Severity::warning, "a1", {"a.ds", 1, 1}});
  model.report({"W-A", drift::ds::model::Severity::warning, "a5 second", {"a.ds", 5, 1}});
  model.sortFindings();
  std::vector<std::string> order;
  for (const auto& f : model.findings()) order.push_back(f.message);
  EXPECT_EQ(order, (std::vector<std::string>{"a1", "a5 first", "a5 second", "b2"}));
}

TEST_F(TestModel, ATableIsKeptByItsDiagramInPlaceOfTheOneBefore) {
  drift::core::rules::Tabulated before;
  before.columns = {"old"};
  model.tabulate("diagram:T", before);
  drift::core::rules::Tabulated table;
  table.columns = {"name"};
  table.rows = {{"A"}};
  table.kinds = {{""}};
  model.tabulate("diagram:T", table);
  ASSERT_EQ(model.tables().size(), 1u);
  EXPECT_EQ(model.tables().at("diagram:T").columns, (std::vector<std::string>{"name"}));
  EXPECT_EQ(model.tables().at("diagram:T").rows.front().front(), "A");
}

TEST_F(TestModel, WhatAReaderDerivedIsKeptUntilTheModelChanges) {
  // a reader keeps what it worked out under its own key; any change of the model drops it, the model reading none of it
  // (DS-926)
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  EXPECT_EQ(model.derived("reader"), nullptr);
  const auto kept = std::make_shared<const int>(7);
  model.keep("reader", kept);
  EXPECT_EQ(model.derived("reader"), kept);
  EXPECT_EQ(model.derived("another"), nullptr);
  model.annotate("p@m::A", "stereotypes", "value");
  EXPECT_EQ(model.derived("reader"), nullptr);
  model.keep("reader", kept);
  model.declare(entity(Kind::Class, "p@m::B", "p@m"));
  EXPECT_EQ(model.derived("reader"), nullptr);
  model.keep("reader", kept);
  model.rename("p@m::B", "p@m::C");
  EXPECT_EQ(model.derived("reader"), nullptr);
}

TEST_F(TestModel, ACopyOrAMoveOfTheModelStartsWithNothingDerived) {
  // what a reader derived refers to the model it read, at its address: a copy or a move carries none of it (DS-926)
  const auto kept = std::make_shared<const int>(7);
  model.keep("reader", kept);
  const drift::ds::model::Model copy = model;
  EXPECT_EQ(copy.derived("reader"), nullptr);
  EXPECT_EQ(model.derived("reader"), kept);  // the model copied still has its own
  drift::ds::model::Model moved = std::move(model);
  EXPECT_EQ(moved.derived("reader"), nullptr);
  moved.keep("reader", kept);
  moved = copy;  // assigned: what was derived from the model it was is not of the one it becomes
  EXPECT_EQ(moved.derived("reader"), nullptr);
}

TEST_F(TestModel, AnAnnotationWritesAFieldAndNothingAnEntityIsIndexedBy) {
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  model.annotate("p@m::A", "stereotypes", "value");
  model.annotate("p@m::A", "stereotypes", "value, equatable");  // written again: the last value stays
  const Entity* a = model.find("p@m::A");
  ASSERT_NE(a, nullptr);
  EXPECT_EQ(a->field("stereotypes"), "value, equatable");
  EXPECT_EQ(model.index().members("p@m"), (std::vector<std::string>{"p@m::A"}));
  EXPECT_THROW(model.annotate("p@m::Nobody", "type", "x"), std::logic_error);  // a defect of ds, not of the design
}

// a derived field left with nothing to say is taken off, the rest of the entity as it was (DS-1193)
TEST_F(TestModel, AFieldTakenOffLeavesTheRestOfTheEntityAsItWas) {
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  model.annotate("p@m::A", "types", "U");
  model.annotate("p@m::A", "stereotypes", "value");
  model.unannotate("p@m::A", "types");
  const Entity* a = model.find("p@m::A");
  ASSERT_NE(a, nullptr);
  EXPECT_EQ(a->fields.count("types"), 0u);
  EXPECT_EQ(a->field("stereotypes"), "value");
  model.unannotate("p@m::A", "types");  // nothing left to take: no change
  EXPECT_EQ(model.index().members("p@m"), (std::vector<std::string>{"p@m::A"}));
  EXPECT_THROW(model.unannotate("p@m::Nobody", "types"), std::logic_error);
}

TEST_F(TestModel, ARefinementJoinsFieldsAndFlagsAndMovesWhereTheEntityIsWritten) {
  Entity header = entity(Kind::Operator, "p@m::A::operator==", "p@m::A");
  header.fields["symbol"] = "==";
  model.declare(header);
  Entity body = header;
  body.fields["returns"] = "bool";
  body.flags = {"const"};
  body.params = {{"other", "A"}};
  body.location = {"a.ds", 7, 3};
  model.refine(body);
  const Entity* op = model.find("p@m::A::operator==");
  ASSERT_NE(op, nullptr);
  EXPECT_EQ(op->field("symbol"), "==");
  EXPECT_EQ(op->field("returns"), "bool");
  EXPECT_TRUE(op->has("const"));
  ASSERT_EQ(op->params.size(), 1u);
  EXPECT_EQ(op->location.line, 7);
  body.params.clear();
  model.refine(body);  // a refinement with no parameters leaves those held
  EXPECT_EQ(model.find("p@m::A::operator==")->params.size(), 1u);
}

TEST_F(TestModel, ARenameCarriesTheFieldsTheMetamodelSaysHoldAnIdentity) {
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  model.declare(entity(Kind::Sequence, "p@m::A::run::sequence", "p@m::A"));
  Entity m = entity(Kind::Message, "p@m::B::go::sequence::m0", "p@m::B::go::sequence");
  m.fields["expands"] = "p@m::A::run::sequence";
  m.fields["subject"] = "p@m::A::run::sequence";  // a name as written: no identity the rename carries
  model.declare(m);
  ASSERT_TRUE(model.rename("p@m::A", "p@m::Z"));
  EXPECT_EQ(model.find("p@m::B::go::sequence::m0")->field("expands"), "p@m::Z::run::sequence");
  EXPECT_EQ(model.find("p@m::B::go::sequence::m0")->field("subject"), "p@m::A::run::sequence");
  EXPECT_EQ(metamodel.identityFields(), (std::vector<std::string>{"expands"}));
}

/// An entity knows the flags it was declared with, and reads a field written as a number.
class TestEntity : public ::testing::Test {};

TEST_F(TestEntity, HasAFlagItWasDeclaredWith) {
  Entity e = entity(Kind::Class, "p@m::A", "p@m");
  e.flags = {"abstract", "dataclass"};
  EXPECT_TRUE(e.has("abstract"));
  EXPECT_FALSE(e.has("many"));
}

TEST_F(TestEntity, ANumberFieldIsReadWholeUpToTheLargestInt) {
  Entity e = entity(Kind::Diagram, "diagram:SEQ_A");
  int n = -1;
  e.fields["depth"] = "2147483647";
  EXPECT_TRUE(e.number("depth", n));
  EXPECT_EQ(n, 2147483647);
  e.fields["depth"] = "007";  // a leading zero is still the number
  EXPECT_TRUE(e.number("depth", n));
  EXPECT_EQ(n, 7);
  e.fields["depth"] = "0";
  EXPECT_TRUE(e.number("depth", n));
  EXPECT_EQ(n, 0);
}

TEST_F(TestEntity, ANumberTooLargeForAnIntIsNoNumberAndNeverAnAbort) {  // DS-337: std::stoi threw out_of_range
  Entity e = entity(Kind::Diagram, "diagram:SEQ_A");
  int n = -1;
  for (const char* written : {"2147483648", "99999999999", "000000000000000000002147483648"}) {
    e.fields["depth"] = written;
    EXPECT_FALSE(e.number("depth", n)) << written;
    EXPECT_EQ(n, -1) << written;  // left as it was
  }
}

TEST_F(TestEntity, AnEmptyUnwrittenOrSignedFieldIsNoNumber) {
  Entity e = entity(Kind::Diagram, "diagram:SEQ_A");
  int n = -1;
  EXPECT_FALSE(e.number("depth", n));  // not written
  for (const char* written : {"", "lots", "*", "-1", "+1", " 3", "3 ", "1.5"}) {
    e.fields["depth"] = written;
    EXPECT_FALSE(e.number("depth", n)) << "'" << written << "'";
  }
  EXPECT_EQ(n, -1);
}

/// A parameter is kept as the binder read it, and a renamed entity carries its parameters and arguments.
class TestParam : public ::testing::Test {};

TEST_F(TestParam, ARenamedEntityCarriesItsParametersAndArguments) {
  const drift::ds::model::Metamodel metamodel;
  Model model{metamodel};
  Entity e = entity(Kind::Function, "p@m::f", "p@m");
  e.params = {{"name", "std::string"}, {"items", "std::vector<int>"}};
  e.args = {"a", "\"b, c\""};
  model.declare(e);
  ASSERT_TRUE(model.rename("p@m::f", "p@m::g"));
  const Entity* g = model.find("p@m::g");
  ASSERT_NE(g, nullptr);
  ASSERT_EQ(g->params.size(), 2u);
  EXPECT_EQ(g->params[1].name, "items");
  EXPECT_EQ(g->params[1].type, "std::vector<int>");
  ASSERT_EQ(g->args.size(), 2u);
  EXPECT_EQ(g->args[1], "\"b, c\"");  // an argument is one value even when its text holds a comma
}

}  // namespace

namespace {

TEST(TestIsArtefact, TheKindsIdentifiedByTheirRevisionAreTheArtefactsAndTheUseCase) {
  const drift::ds::model::Metamodel metamodel;
  for (Kind k : {Kind::Requirement, Kind::Verification, Kind::Constraint, Kind::UseCase})
    EXPECT_TRUE(metamodel.isArtefact(k)) << metamodel.nameOf(k);
  for (Kind k : {Kind::Package, Kind::Module, Kind::Class, Kind::Interface, Kind::Rule, Kind::Outcome})
    EXPECT_FALSE(metamodel.isArtefact(k)) << metamodel.nameOf(k);
}

}  // namespace

namespace {

// DS-623: what the metamodel says a sequence is the behaviour of is what behaviour-of joins it to, every
// subject named in its meaning; it said three of the eight.
TEST(TestSequenceMeaning, ASequenceSaysItIsTheBehaviourOfEverySubjectItMayHave) {
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::RelationSpec* behaviourOf = metamodel.relationOf("behaviour-of");
  ASSERT_NE(behaviourOf, nullptr);
  const std::string& meaning = metamodel.specOf(Kind::Sequence).meaning;
  int subjects = 0;
  for (const auto& [from, to] : behaviourOf->pairs) {
    if (from != Kind::Sequence) continue;
    ++subjects;
    const std::string name = to == Kind::UseCase ? "use case" : metamodel.nameOf(to);
    EXPECT_NE(meaning.find(name), std::string::npos) << name << " is not in: " << meaning;
  }
  EXPECT_EQ(subjects, 9);  // and a requirement, whose story it tells (DDEV-1700)
}

/// A name declared again as another kind says what the first was, with its article: "as an interface", "as a class"
/// (DS-615), so the message reads whatever the kind's first letter.
TEST_F(TestModel, ADuplicateOfAnotherKindSaysWhatTheFirstWasWithItsArticle) {
  model.declare(entity(Kind::Interface, "p@m::A", "p@m"));
  model.declare(entity(Kind::Class, "p@m::A", "p@m"));
  model.declare(entity(Kind::Class, "p@m::B", "p@m"));
  model.declare(entity(Kind::Enum, "p@m::B", "p@m"));
  ASSERT_EQ(findings("E-DUPLICATE-IDENTITY"), 2);
  EXPECT_NE(model.findings()[0].message.find(", as an interface)"), std::string::npos) << model.findings()[0].message;
  EXPECT_NE(model.findings()[1].message.find(", as a class)"), std::string::npos) << model.findings()[1].message;
}

TEST_F(TestModel, ACopySharesItsNames) {
  // the drawing is a copy (DS-1116): it keeps its names in the same store as the design (DS-1322)
  model.relate({"uses", "p@m::A", "p@m::B", {}, ""});
  const Model drawing = model;
  EXPECT_EQ(&drawing.names(), &model.names());
  EXPECT_EQ(model.sharedNames().use_count(), 2);
}

TEST_F(TestModel, ModelsGivenOneStoreKeepTheirOwnRelations) {
  // a history's versions share their names; each still answers only what it relates (DS-1322)
  const auto names = std::make_shared<drift::ds::model::Names>();
  Model first(metamodel, names), second(metamodel, names);
  first.relate({"uses", "p@m::A", "p@m::B", {}, ""});
  second.relate({"owns", "p@m::C", "p@m::A", {}, "1"});
  EXPECT_EQ(&first.names(), &second.names());
  EXPECT_NE(names->find("p@m::B"), drift::ds::model::Names::kNone);
  EXPECT_TRUE(second.index().relationsFrom("p@m::A").empty());  // the store holds A; second relates nothing from it
  EXPECT_EQ(first.index().from("p@m::A").size(), 1u);
  EXPECT_EQ(second.index().to("p@m::A").size(), 1u);
  EXPECT_TRUE(first.index().relationsTo("p@m::A").empty());
}

}  // namespace

namespace {

/// An entity's fingerprint reads every member (DS-1255): the same entity gives the same number, and a change to any
/// member, a parameter, a transition, a rule and its literals and where each is written among them, gives another.
TEST(TestEntityFingerprint, AChangeToAnyMemberChangesIt) {
  drift::ds::model::Entity a;
  a.id = "p@m::C";
  a.name = "C";
  a.scope = "p@m";
  a.fields["language"] = "cpp";
  a.flags.push_back("abstract");
  a.params.push_back({"x", "int", "0"});
  a.args.push_back("y");
  a.transitions.push_back({"Idle", "Busy", "go", "ready", "done", {"a.ds", 3, 1, 3, 9}});
  a.rules.push_back({"Open", {{false, "door", "=", "open"}}, {"a.ds", 5, 1, 5, 9}});
  a.written.push_back({"language", {"a.ds", 2, 3, 2, 16}, {"a.ds", 2, 13, 2, 16}});
  a.location = {"a.ds", 1, 1, 1, 9};
  EXPECT_EQ(a.fingerprint(), drift::ds::model::Entity(a).fingerprint());
  const std::vector<void (*)(drift::ds::model::Entity&)> changes = {
      [](drift::ds::model::Entity& e) { e.kind = drift::ds::model::Kind::Module; },
      [](drift::ds::model::Entity& e) { e.name = "D"; },
      [](drift::ds::model::Entity& e) { e.scope = "p"; },
      [](drift::ds::model::Entity& e) { e.fields["language"] = "go"; },
      [](drift::ds::model::Entity& e) { e.written[0].key = "note"; },
      [](drift::ds::model::Entity& e) { e.written[0].location.line = 3; },
      [](drift::ds::model::Entity& e) { e.written[0].value.column = 14; },
      [](drift::ds::model::Entity& e) { e.flags.push_back("static"); },
      [](drift::ds::model::Entity& e) { e.params[0].defaultValue = "1"; },
      [](drift::ds::model::Entity& e) { e.args.clear(); },
      [](drift::ds::model::Entity& e) { e.transitions[0].guard = "set"; },
      [](drift::ds::model::Entity& e) { e.transitions[0].location.endColumn = 10; },
      [](drift::ds::model::Entity& e) { e.rules[0].literals[0].negated = true; },
      [](drift::ds::model::Entity& e) { e.rules[0].location.line = 6; },
      [](drift::ds::model::Entity& e) { e.location.file = "b.ds"; },
      [](drift::ds::model::Entity& e) { e.expected = true; },
  };
  for (std::size_t i = 0; i < changes.size(); ++i) {
    drift::ds::model::Entity b = a;
    changes[i](b);
    EXPECT_NE(a.fingerprint(), b.fingerprint()) << "change " << i;
  }
}

}  // namespace
