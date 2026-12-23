// @verifies VER-00005-2
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>

#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

const char* kDesign =
    "package p {\n"
    "  module m {\n"
    "    class A {\n"
    "      - refs shares b: B\n"
    "      + run() -> void\n"
    "    }\n"
    "    class B\n"
    "  }\n"
    "}\n";

/// The model of a design as JSON (REQ-00005-1): what the texts declare, relate and get wrong comes
/// out as three arrays, each entry located in the text that wrote it.
class TestExportOfADesign : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  static const nlohmann::json* byId(const nlohmann::json& entities, const std::string& id) {
    for (const auto& e : entities)
      if (e["id"] == id) return &e;
    return nullptr;
  }
};

TEST_F(TestExportOfADesign, TheThreeArraysCarryWhatTheTextDeclaresRelatesAndGetsWrong) {
  const auto doc = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", kDesign}}));
  const nlohmann::json* a = byId(doc["entities"], "p@m::A");
  ASSERT_NE(a, nullptr);
  EXPECT_EQ((*a)["kind"], "class");
  EXPECT_EQ((*a)["scope"], "p@m");
  EXPECT_EQ((*a)["location"]["file"], "a.ds");
  EXPECT_EQ((*a)["location"]["line"], 3);
  EXPECT_FALSE((*a)["expected"]);
  const nlohmann::json* attribute = byId(doc["entities"], "p@m::A::b");
  ASSERT_NE(attribute, nullptr);
  EXPECT_EQ((*attribute)["flags"][0], "refs");
  EXPECT_EQ((*attribute)["fields"]["visibility"], "-");
  const nlohmann::json* b = byId(doc["entities"], "p@m::B");
  ASSERT_NE(b, nullptr);
  EXPECT_FALSE((*b)["expected"]);

  bool refs = false;
  for (const auto& r : doc["relations"]) {
    if (r["kind"] != "refs") continue;
    refs = true;
    EXPECT_EQ(r["from"], "p@m::A::b");
    EXPECT_EQ(r["to"], "p@m::B");
    EXPECT_TRUE(r.contains("multiplicity"));
    EXPECT_EQ(r["location"]["line"], 4);
  }
  EXPECT_TRUE(refs);

  ASSERT_EQ(doc["findings"].size(), 1u);
  EXPECT_EQ(doc["findings"][0]["code"], "E-MODIFIER-CONFLICT");  // refs and shares at once: the first is kept
  EXPECT_EQ(doc["findings"][0]["severity"], "error");
  EXPECT_EQ(doc["findings"][0]["location"]["file"], "a.ds");
  EXPECT_EQ(doc["findings"][0]["location"]["line"], 4);
}

TEST_F(TestExportOfADesign, TheCompactFormSaysTheSameOnOneLine) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::ds::model::Model model = drift::ds::api::Api(metamodel).load({parser.parseText("a.ds", kDesign)});
  drift::core::emit::JsonSink indented(true, true), flat(false, true);
  drift::ds::exporter::JsonExport(metamodel).render(model, indented);
  drift::ds::exporter::JsonExport(metamodel).render(model, flat);
  const std::string pretty = indented.result();
  const std::string compact = flat.result();
  EXPECT_NE(pretty.find('\n'), std::string::npos);
  EXPECT_EQ(compact.find('\n'), std::string::npos);
  EXPECT_EQ(nlohmann::json::parse(pretty), nlohmann::json::parse(compact));
  EXPECT_EQ(nlohmann::json::parse(compact)["entities"],
            nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", kDesign}}))["entities"]);
}

}  // namespace

/// A definition's parameters, in the order written, are among its fields as a names field reads back (REQ-00914-1):
/// a host that reads the export can apply the definition to as many arguments as it takes.
// @verifies VER-00914-1
TEST_F(TestExportOfADesign, ADefinitionsParametersAreAmongItsFields) {
  const char* design =
      "package p {\n"
      "  module m {\n"
      "    class A\n"
      "    definition reaches(a, b) {\n"
      "      if a uses b\n"
      "    }\n"
      "    definition one(x) {\n"
      "      if x is class\n"
      "    }\n"
      "  }\n"
      "}\n";
  const auto doc = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", design}}));
  const nlohmann::json* reaches = byId(doc["entities"], "p@m::reaches");
  ASSERT_NE(reaches, nullptr);
  EXPECT_EQ((*reaches)["fields"]["parameters"], "a, b");
  EXPECT_EQ((*reaches)["fields"]["if"], "a uses b");
  const nlohmann::json* one = byId(doc["entities"], "p@m::one");
  ASSERT_NE(one, nullptr);
  EXPECT_EQ((*one)["fields"]["parameters"], "x");
  for (const auto& f : doc["findings"]) EXPECT_NE(f["code"], "W-FIELD-UNKNOWN") << f.dump();
}

/// A rule's and a definition's clauses, one record per line written in order, each with its key and the place of
/// each range or literal on it (REQ-00968-1): two if lines are two records, and the fields keep their joined texts.
// @verifies VER-00968-1
TEST_F(TestExportOfADesign, EachClauseOfARuleOrADefinitionSaysWhereItsPartsAreWritten) {
  const char* design =
      "package p {\n"
      "  module m {\n"
      "    class A\n"
      "    definition concrete(c) {\n"
      "      if m in c, m is method, not m is abstract\n"
      "      if m in c, m is attribute\n"
      "    }\n"
      "    rule none-concrete {\n"
      "      for class c in p@m, class d in p@m\n"
      "      where c != d\n"
      "      where c is class\n"
      "      never concrete(c)\n"
      "    }\n"
      "  }\n"
      "}\n";
  const auto doc = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", design}}));
  const nlohmann::json* definition = byId(doc["entities"], "p@m::concrete");
  ASSERT_NE(definition, nullptr);
  const nlohmann::json& cases = (*definition)["clauses"];
  ASSERT_EQ(cases.size(), 2u);
  EXPECT_EQ(cases[0]["key"], "if");
  EXPECT_EQ(cases[0]["location"]["line"], 5);
  EXPECT_EQ(cases[0]["parts"].size(), 3u);
  EXPECT_EQ(cases[1]["location"]["line"], 6);
  EXPECT_EQ(cases[1]["parts"].size(), 2u);
  EXPECT_EQ(cases[1]["parts"][1]["column"], 18);  // m is attribute
  EXPECT_EQ(cases[1]["parts"][1]["file"], "a.ds");
  EXPECT_EQ((*definition)["fields"]["if"], "m in c, m is method, not m is abstract; m in c, m is attribute");

  const nlohmann::json* rule = byId(doc["entities"], "p@m::none-concrete");
  ASSERT_NE(rule, nullptr);
  const nlohmann::json& clauses = (*rule)["clauses"];
  ASSERT_EQ(clauses.size(), 4u);
  EXPECT_EQ(clauses[0]["key"], "for");
  EXPECT_EQ(clauses[0]["parts"].size(), 2u);  // two ranges on one line
  EXPECT_EQ(clauses[1]["key"], "where");      // two where lines are two records, as the field joins them
  EXPECT_EQ(clauses[1]["location"]["line"], 10);
  EXPECT_EQ(clauses[2]["key"], "where");
  EXPECT_EQ(clauses[2]["location"]["line"], 11);
  EXPECT_EQ((*rule)["fields"]["where"], "c != d; c is class");
  EXPECT_EQ(clauses[3]["key"], "never");
  EXPECT_EQ(clauses[3]["location"]["line"], 12);
  EXPECT_EQ(byId(doc["entities"], "p@m::A")->count("clauses"), 0u);  // only rules and definitions carry them
}

/// A clause's part is where ds places its own finding about it (REQ-00968-1): the literal applying a definition no
/// one declares has the place of the E-RULE-UNKNOWN finding.
// @verifies VER-00968-1
TEST_F(TestExportOfADesign, AClauseIsPlacedWhereDsPlacesItsFindingAboutIt) {
  const char* design =
      "package p {\n"
      "  module m {\n"
      "    class A\n"
      "    rule r {\n"
      "      for class c in p@m\n"
      "      never c is class, nowhere(c)\n"
      "    }\n"
      "  }\n"
      "}\n";
  const auto doc = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", design}}));
  const nlohmann::json* finding = nullptr;
  for (const auto& f : doc["findings"])
    if (f["code"] == "E-RULE-UNKNOWN") finding = &f;
  ASSERT_NE(finding, nullptr);
  const nlohmann::json* rule = byId(doc["entities"], "p@m::r");
  ASSERT_NE(rule, nullptr);
  const nlohmann::json& part = (*rule)["clauses"][1]["parts"][1];
  EXPECT_EQ(part["line"], (*finding)["location"]["line"]);
  EXPECT_EQ(part["column"], (*finding)["location"]["column"]);
}

/// A callable's and a template's parameters as the binder read them, param_records beside the params text
/// (REQ-01425-1): the default a call may leave out is there, though the text leaves it out; nothing not written is.
// @verifies VER-01425-1
TEST_F(TestExportOfADesign, EachParameterIsARecordWithItsNameTypeAndDefault) {
  const char* design =
      "package p {\n"
      "  module m {\n"
      "    class Box<T> {\n"
      "      + put(item: T, times: int = 1) -> void\n"
      "    }\n"
      "    function pad(a: int, b: int = 0) -> int {\n"
      "    }\n"
      "    function none() -> int {\n"
      "    }\n"
      "  }\n"
      "}\n";
  const auto doc = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", design}}));
  const nlohmann::json* pad = byId(doc["entities"], "p@m::pad");
  ASSERT_NE(pad, nullptr);
  EXPECT_EQ((*pad)["fields"]["params"], "a: int, b: int");  // the text, as before
  EXPECT_EQ((*pad)["fields"]["param_records"],
            nlohmann::json::parse(R"([{"name": "a", "type": "int"}, {"default": "0", "name": "b", "type": "int"}])"));
  const nlohmann::json* put = byId(doc["entities"], "p@m::Box<1>::put");
  ASSERT_NE(put, nullptr);
  EXPECT_EQ((*put)["fields"]["param_records"][1], nlohmann::json::parse(R"({"default": "1", "name": "times", "type": "int"})"));
  const nlohmann::json* box = byId(doc["entities"], "p@m::Box<1>");  // a template is named by its arity
  ASSERT_NE(box, nullptr);
  EXPECT_EQ((*box)["fields"]["param_records"], nlohmann::json::parse(R"([{"name": "T"}])"));  // a template's, no bound
  const nlohmann::json* none = byId(doc["entities"], "p@m::none");
  ASSERT_NE(none, nullptr);
  EXPECT_FALSE((*none)["fields"].contains("param_records"));
}
