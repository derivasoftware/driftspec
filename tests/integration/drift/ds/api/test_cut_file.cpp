#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/api/Api.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// A file that does not parse is said once, where it breaks, and what only echoes the cut is not
/// reported until it parses (REQ-00167-1, DS-304).
class TestCutFile : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  std::vector<nlohmann::json> findings(const drift::ds::api::Files& files) const {
    const auto report = nlohmann::json::parse(drift::ds::api::Api(metamodel).check(files));
    return {report["findings"].begin(), report["findings"].end()};
  }
};

TEST_F(TestCutFile, ALostBraceIsReportedAtTheBlockItLeavesOpen) {
  const std::string text =
      "package p {\n  module m {\n    class A {\n      + run() -> int\n\n    class B {\n      + stop() -> int\n    }\n  }\n}\n";
  const auto all = findings({{"a.ds", text}});
  ASSERT_EQ(all.size(), 1u);
  EXPECT_EQ(all[0]["code"], "E-SYNTAX");
  EXPECT_EQ(all[0]["location"]["line"], 3);  // where class A opens
  EXPECT_NE(all[0]["message"].get<std::string>().find("`class A {` is not closed; line 6"), std::string::npos) << all[0]["message"];
}

// SIN-07 (DS-614): one wrong line inside a block, a member in an enum or a member with no mark, made the whole file one
// ERROR and left nothing of it in the model. It is one error now, on its line, and what is around it is read. (A field
// in an enum was the first example; an enum's body takes fields since DS-255, a note among them.)
TEST_F(TestCutFile, OneWrongLineInABlockLeavesWhatIsAroundIt) {
  for (const std::string& wrong : {std::string("    enum E {\n      + size: int\n      a, b\n    }\n"),
                                   std::string("    class E {\n      margin() -> int\n    }\n")}) {
    const std::string text = "package p {\n  module m {\n" + wrong + "    class B { }\n  }\n}\n";
    const auto all = findings({{"a.ds", text}});
    ASSERT_EQ(all.size(), 1u) << wrong;
    EXPECT_EQ(all[0]["code"], "E-SYNTAX");
    EXPECT_EQ(all[0]["location"]["line"], 4) << wrong;  // the wrong line, not the top of the file
    const auto exported = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel({{"a.ds", text}}));
    bool sibling = false;
    for (const auto& e : exported["entities"]) sibling |= e["id"] == "p@m::B";
    EXPECT_TRUE(sibling) << "the class beside the wrong line is read: " << wrong;
  }
  // SIN-08: a member written with no visibility mark is told the marks it may take
  const auto unmarked = findings({{"b.ds", "package p {\n  module m {\n    class A {\n      margin() -> int\n    }\n  }\n}\n"}});
  ASSERT_EQ(unmarked.size(), 1u);
  EXPECT_NE(unmarked[0]["message"].get<std::string>().find("+, -, #, @annotation, key: value"), std::string::npos)
      << unmarked[0]["message"];
}

// SIN-16 (DS-620): a name in a letter that is not ASCII stopped the file with the parser's detail alone; it now says
// which letter, and how a name is written
TEST_F(TestCutFile, AFileThatStopsAtALetterThatIsNotAsciiSaysWhichAndHowANameIsWritten) {
  const auto all = findings({{"a.ds", "package p {\n  module almac\xc3\xa9n {\n    class A { }\n  }\n}\n"}});
  ASSERT_EQ(all.size(), 1u);
  EXPECT_EQ(all[0]["code"], "E-SYNTAX");
  EXPECT_EQ(all[0]["location"]["line"], 2);
  EXPECT_NE(all[0]["message"].get<std::string>().find("a name is written in ASCII letters, digits, _ and -, and \xc3\xa9 is not one"),
            std::string::npos)
      << all[0]["message"];
  // an error at an ASCII character says nothing of it
  const auto plain = findings({{"b.ds", "package p {\n  module m {\n    class A { ?\n  }\n}\n"}});
  for (const auto& f : plain) EXPECT_EQ(f["message"].get<std::string>().find("ASCII"), std::string::npos) << f["message"];
}

// DS-654: a file with two mistakes said only the first; each is said now, where it is, and what only echoes one of
// them is not: the brace an earlier error left to close, a second error on a line already said
TEST_F(TestCutFile, EachMistakeOfAFileIsSaidAndWhatOnlyEchoesOneIsNot) {
  const auto lines = [&](const std::string& text) {
    std::vector<int> out;
    for (const auto& f : findings({{"a.ds", text}}))
      if (f["code"] == "E-SYNTAX") out.push_back(f["location"]["line"].get<int>());
    return out;
  };
  // two mistakes in two packages
  EXPECT_EQ(lines("package p {\n  module m {\n    class A {\n      margin() -> int\n    }\n  }\n}\n"
                  "package q {\n  module n {\n    class B {\n      + bad bad bad\n    }\n  }\n}\n"),
            (std::vector<int>{4, 11}));
  // two misspelt openers: their closing braces, left over at the top of the file, are no mistake of their own. Since a
  // module takes variables (DS-26), + run starts one, recovery wraps both openers in one error, and the narrower error
  // inside it would be said, line 4. DS-978 (driftcore SyntaxError) says the outer one where it starts, {3}; clas B
  // is plain nodes inside that one error, where recovery restarted a declaration, and DS-986 says it too: {3, 6}
  EXPECT_EQ(lines("package p {\n  module m {\n    clas A {\n      + run() -> int\n    }\n    clas B {\n      + stop() -> int\n"
                  "    }\n  }\n}\n"),
            (std::vector<int>{3, 6}));
  // a misspelt opener is one mistake (DS-875, NEW-25): what is in its block and what the parser then reads in the
  // wrong place echo it; a real mistake after it, where the parser is back on track, is still said
  const std::string misspelt =
      "package p {\n  module m {\n    clas Shelf {\n      - owns many boxes: std::vector<Box>\n"
      "      + pick(item: std::string) -> bool\n    }\n    dataclass Box {\n      + item: std::string\n"
      "      + units: int\n    }\n";
  EXPECT_EQ(lines(misspelt + "  }\n}\n"), (std::vector<int>{3}));  // the shop's misspelt Shelf gave four
  EXPECT_EQ(lines(misspelt + "  }\n}\npackage q {\n  module n {\n    class C {\n      margin() -> int\n    }\n  }\n}\n"),
            (std::vector<int>{3, 16}));
  // one wrong line is one mistake, however many places the parser stopped on it
  EXPECT_EQ(lines("package p {\n  module m {\n    class Ni\xc3\xb1o { }\n  }\n}\n").size(), 1u);
}

TEST_F(TestCutFile, WhatOnlyEchoesTheCutGoesAndTheOtherFilesKeepTheirFindings) {
  // a.ds loses the rest of its module to the lost brace; b.ds names what was cut, and breaks a rule of its own
  const std::string cut = "package p {\n  module m {\n    class A {\n      + run() -> int\n\n    class B { }\n  }\n}\n";
  const std::string other = "package q {\n  module n {\n    class C {\n      - refs b: p@m::B\n      bogus: field\n    }\n  }\n}\n";
  bool syntax = false, own = false, echo = false;
  for (const auto& f : findings({{"a.ds", cut}, {"b.ds", other}})) {
    syntax |= f["code"] == "E-SYNTAX" && f["location"]["file"] == "a.ds";
    own |= f["code"] == "W-FIELD-UNKNOWN" && f["location"]["file"] == "b.ds";
    echo |= f["code"] == "W-REF-UNDECLARED" || (f["location"]["file"] == "a.ds" && f["code"] != "E-SYNTAX");
  }
  EXPECT_TRUE(syntax);
  EXPECT_TRUE(own);  // a finding of an intact file stays
  EXPECT_FALSE(echo);
}

TEST_F(TestCutFile, AFileThatIsNotUtf8IsSaidOnceAndWhatOnlyEchoesItGoes) {
  // DS-411: a.ds, with a Latin-1 é, declares the requirement b.ds names and breaks a rule of its own; nothing of it is
  // read, so the name b.ds gives is declared nowhere and its field goes unread: only echoes of the cut
  const std::string latin1 =
      "package p {\n  requirement REQ-00001-1 {\n    title: caf\xe9\n  }\n  module m {\n    class A {\n      bogus: field\n    }\n  }\n}\n";
  const std::string other = "package q {\n  module n {\n    class C {\n      @requirement REQ-00001-1\n      bogus: field\n    }\n  }\n}\n";
  const drift::ds::api::Files files{{"a.ds", latin1}, {"b.ds", other}};
  int encoding = 0;
  bool own = false, echo = false;
  for (const auto& f : findings(files)) {
    if (f["code"] == "E-ENCODING") {
      ++encoding;
      EXPECT_EQ(f["location"]["file"], "a.ds");
      EXPECT_EQ(f["location"]["line"], 3);
      EXPECT_EQ(f["location"]["column"], 15);
    }
    own |= f["code"] == "W-FIELD-UNKNOWN" && f["location"]["file"] == "b.ds";
    echo |= f["code"] == "W-REF-UNDECLARED" || (f["location"]["file"] == "a.ds" && f["code"] != "E-ENCODING");
  }
  EXPECT_EQ(encoding, 1);
  EXPECT_TRUE(own);  // a finding of an intact file stays
  EXPECT_FALSE(echo);
  // what the writers are handed is UTF-8: the export and the viewer are written, the finding among them
  const auto exported = nlohmann::json::parse(drift::ds::api::Api(metamodel).exportModel(files));
  EXPECT_EQ(exported["findings"][0]["code"], "E-ENCODING");
  EXPECT_FALSE(drift::ds::api::Api(metamodel).page(files, "cut", {}).empty());
}

}  // namespace
