// System qualification: ds driven from outside, as a user drives it, one test
// per promise of the system requirements (design/requirements.ds). Nothing
// here links the engine: the binary, its arguments, its output, its exit code.
// @verifies SVER-00002-7
#include <gtest/gtest.h>

#include "Budget.hpp"
#include "HundredClasses.hpp"
#ifndef _WIN32
#include <sys/resource.h>
#include <sys/wait.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace {

struct Outcome {
  std::string out;
  int code = -1;
};

/// What ds writes on stdout and its exit code; `said` adds what it says on stderr, after it.
Outcome ds(const std::string& args, bool said = false) {
  Outcome run;
#ifdef _WIN32
  // cmd.exe takes the whole line in one more pair of quotes; the exit code comes back as it is (DS-283)
  const std::string command = "\"\"" + std::string(DRIFTSPEC_DS_BIN) + "\" " + args + (said ? " 2>&1\"" : " 2>NUL\"");
  FILE* p = ::_popen(command.c_str(), "rb");
#else
  const std::string command = std::string(DRIFTSPEC_DS_BIN) + " " + args + (said ? " 2>&1" : " 2>/dev/null");
  FILE* p = ::popen(command.c_str(), "r");
#endif
  if (!p) return run;
  char buffer[4096];
  size_t n;
  while ((n = std::fread(buffer, 1, sizeof buffer, p)) > 0) run.out.append(buffer, n);
#ifdef _WIN32
  run.code = ::_pclose(p);
#else
  const int status = ::pclose(p);
  run.code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
  return run;
}

/// A fresh folder of the system's temporary directory, for one test: removed by the test when it is done.
std::string scratch(const std::string& name) {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = std::filesystem::temp_directory_path() / (name + "-" + std::to_string(stamp));
  std::filesystem::create_directories(dir);
  return dir.generic_string();
}

std::string examples(const std::string& corpus) { return std::string(DRIFTSPEC_CORPUS_DIR) + "/" + corpus; }

int widest(const std::string& text) {
  int w = 0, current = 0;
  for (unsigned char c : text) {
    if (c == '\n') {
      w = std::max(w, current);
      current = 0;
    } else if ((c & 0xC0) != 0x80) {
      ++current;  // one cell per code point
    }
  }
  return std::max(w, current);
}

class TestQualification : public ::testing::Test {};

// SREQ-00001-1: one model, one identity per entity, duplicates reported
// @verifies SVER-00001-1
TEST_F(TestQualification, AWorkspaceLoadsIntoOneModelWithOneIdentityPerEntity) {
  const auto exported = nlohmann::json::parse(ds("export " + examples("static")).out);
  bool model = false, scopedCheck = false;
  for (const auto& e : exported["entities"]) {
    model |= e["id"] == "ds@ds::Model";
    scopedCheck |= e["id"] == "ds@ds::ScopedCheck" && e["scope"] == "ds@ds";
  }
  EXPECT_TRUE(model);
  EXPECT_TRUE(scopedCheck);
  const Outcome missing = ds("check " + examples("nowhere"));  // a workspace that is not a directory is refused, never a crash
  EXPECT_EQ(missing.code, 2);                                  // as bad usage (cli::check exit 2), not as a design with errors
  const Outcome twice = ds("check " + examples("behaviour"));
  EXPECT_NE(twice.out.find("E-DUPLICATE-IDENTITY"), std::string::npos);  // the same scenario declared twice
  EXPECT_EQ(twice.code, 1);
}

// SREQ-00002-1: every incoherence is a finding with code, severity and location; a dangling reference never stops the load
TEST_F(TestQualification, EveryIncoherenceIsAFindingAtItsLocation) {
  const Outcome check = ds("check " + examples("artefacts"));
  // a line of its own, read line by line: std::regex::multiline is not in every standard library (DS-283)
  const std::regex line(R"([^\n]+\.ds:[0-9]+:[0-9]+  [EW]-[A-Z-]+  .+)");
  bool found = false;
  std::istringstream lines(check.out);
  for (std::string l; std::getline(lines, l);) {
    if (!l.empty() && l.back() == '\r') l.pop_back();
    found |= std::regex_match(l, line);
  }
  EXPECT_TRUE(found);
  EXPECT_NE(check.out.find("E-REF-UNPINNED"), std::string::npos);
  EXPECT_NE(check.out.find("W-REVISION-DRIFT"), std::string::npos);
  EXPECT_EQ(check.code, 1);  // an error among the findings
  const auto exported = nlohmann::json::parse(ds("export " + examples("static")).out);
  EXPECT_GT(exported["entities"].size(), 50u);  // loaded whole, with its E-TEMPLATE-BOUND
  bool bound = false;
  for (const auto& f : exported["findings"]) bound |= f["code"] == "E-TEMPLATE-BOUND" && f["severity"] == "error";
  EXPECT_TRUE(bound);
}

// SREQ-00003-3: artefacts linked to the design by revision, boxes and classes alike
// DS-120: ds check --json prints the one shape of a check, the one driftspec.check returns
TEST_F(TestQualification, TheCheckJsonSaysTheFindingsAndTheCounts) {
  const Outcome check = ds("check --json " + examples("artefacts"));
  const auto out = nlohmann::json::parse(check.out);
  for (const char* key : {"findings", "entities", "expected", "relations", "errors"}) EXPECT_TRUE(out.contains(key)) << key;
  EXPECT_GT(out["errors"].get<int>(), 0);
  EXPECT_EQ(check.code, 1);
}

// DS-1140: ds check stops a broken rule's findings at ten and counts the rest; asked with --all, it tells every break
// of the rule as its own finding, in text and in --json, and says nothing else differently
// @verifies SVER-01562-1
TEST_F(TestQualification, TheCheckTellsEveryBreakOfARuleWhenAskedForAll) {
  const std::string tmp = scratch("every-break");
  std::string text = "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n";
  for (int c = 0; c < 12; ++c) text += "    class C" + std::to_string(c) + " { }\n";
  std::ofstream(tmp + "/a.ds") << text
                               << "    rule r {\n      @requirement REQ-00001-1\n      for class c in p\n      never c is class\n"
                                  "    }\n  }\n}\n";
  const auto broken = [](const std::string& out) {
    std::size_t n = 0, more = 0;
    std::istringstream lines(out);
    for (std::string l; std::getline(lines, l);)
      if (l.find("E-RULE-BROKEN") != std::string::npos) {
        ++n;
        if (l.find("more times") != std::string::npos) ++more;
      }
    return std::make_pair(n, more);
  };
  const Outcome some = ds("check " + tmp);
  EXPECT_EQ(broken(some.out), std::make_pair(std::size_t{11}, std::size_t{1})) << some.out;  // ten, and 2 more times
  const Outcome all = ds("check --all " + tmp);
  EXPECT_EQ(broken(all.out), std::make_pair(std::size_t{12}, std::size_t{0})) << all.out;
  EXPECT_EQ(all.code, some.code);  // a rule broken is an error either way
  const Outcome json = ds("check --all --json " + tmp);
  const auto parsed = nlohmann::json::parse(json.out);  // named: a range-for keeps no temporary its range is read from
  std::size_t inJson = 0;
  for (const auto& f : parsed["findings"])
    if (f["code"] == "E-RULE-BROKEN") {
      ++inJson;
      EXPECT_EQ(f["message"].get<std::string>().find("more times"), std::string::npos) << f;
    }
  EXPECT_EQ(inJson, 12u);
  std::filesystem::remove_all(tmp);
}

// DS-1146 (SVER-01633-1): a check whose only broken rules are warning rules passes, telling each breach as
// W-RULE-BROKEN; an error rule broken beside it fails the check
// @verifies SVER-01633-1
TEST_F(TestQualification, ACheckWhoseOnlyBrokenRulesAreWarningsPasses) {
  const std::string tmp = scratch("warning-rules");
  const auto rule = [](const std::string& name, const std::string& severity) {
    return "    rule " + name + " {\n      @requirement REQ-00001-1\n      severity: " + severity +
           "\n      for class c in p\n      never c is class\n    }\n";
  };
  const auto write = [&](const std::string& rules) {
    std::ofstream(tmp + "/a.ds") << "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n    class A { }\n"
                                 << rules << "  }\n}\n";
  };
  write(rule("pending", "warning"));
  const Outcome warned = ds("check " + tmp);
  EXPECT_EQ(warned.code, 0) << warned.out;
  EXPECT_NE(warned.out.find("W-RULE-BROKEN"), std::string::npos) << warned.out;
  EXPECT_EQ(warned.out.find("E-RULE-BROKEN"), std::string::npos) << warned.out;
  write(rule("pending", "warning") + rule("strict", "error"));
  const Outcome failed = ds("check " + tmp);
  EXPECT_EQ(failed.code, 1) << failed.out;
  EXPECT_NE(failed.out.find("E-RULE-BROKEN"), std::string::npos) << failed.out;
  std::filesystem::remove_all(tmp);
}

// DS-431: a check that says nothing of the coverage reads as a design done; it says how much is open and where it is
// listed, never fails for it, and says nothing more when nothing is open
// @verifies SVER-00030-2
TEST_F(TestQualification, TheCheckSaysHowMuchCoverageIsOpenAndWhereItIsListed) {
  std::vector<std::string> lines;
  const Outcome open = ds("check " + examples("diag"));
  std::istringstream text(open.out);
  for (std::string l; std::getline(text, l);) lines.push_back(l.empty() || l.back() != '\r' ? l : l.substr(0, l.size() - 1));
  ASSERT_GE(lines.size(), 2u);
  EXPECT_NE(lines[lines.size() - 2].find(" findings · 3 open"), std::string::npos) << lines[lines.size() - 2];
  EXPECT_EQ(lines.back(), "3 open items of coverage: ds query " + examples("diag") + " coverage lists them");
  EXPECT_EQ(open.code, 0);  // coverage is no finding: it never fails the check
  const Outcome clean = ds("check " + examples("branches"));
  EXPECT_EQ(clean.out.find("open"), std::string::npos) << clean.out;
  EXPECT_EQ(clean.code, 0);
}

// SREQ-00002-1: a file that does not parse is a finding like any other, whatever the text it quotes (DS-334)
TEST_F(TestQualification, ASyntaxErrorQuotingAWideCharacterComesBackAsJson) {
  const std::string tmp = scratch("ds-wide-quote");
  std::ofstream(tmp + "/a.ds") << "package a { }\n&c><le only knows it  \u2192 aggregation\n";
  const Outcome check = ds("check --json " + tmp);
  EXPECT_EQ(check.code, 1) << check.out;
  const auto out = nlohmann::json::parse(check.out);
  ASSERT_FALSE(out["findings"].empty());
  EXPECT_EQ(out["findings"][0]["code"], "E-SYNTAX");
  std::filesystem::remove_all(tmp);
}

// SREQ-00002-1: a file that is not UTF-8 is a finding at its first such byte, and every command still writes (DS-411):
// a Latin-1 é once checked clean while export, render -f json and query --json failed naming no file
TEST_F(TestQualification, AFileThatIsNotUtf8IsAFindingAtItsByteAndEveryCommandStillWrites) {
  const std::string tmp = scratch("ds-latin1");
  std::ofstream(tmp + "/latin1.ds", std::ios::binary)
      << "package p {\n  requirement REQ-00001-1 {\n    status: draft\n    title: caf\xe9 latin1\n  }\n}\n";
  std::ofstream(tmp + "/good.ds", std::ios::binary) << "package q {\n  module n {\n    class C {\n      bogus: field\n    }\n  "
                                                       "}\n}\n\ndiagram CL_Q {\n  kind: class\n  include: q@n::*\n}\n";
  const Outcome text = ds("check " + tmp);
  EXPECT_EQ(text.code, 1) << text.out;
  EXPECT_NE(text.out.find("latin1.ds:4:15"), std::string::npos) << text.out;
  EXPECT_NE(text.out.find("E-ENCODING"), std::string::npos) << text.out;

  const Outcome check = ds("check --json " + tmp);
  EXPECT_EQ(check.code, 1) << check.out;
  bool encoding = false, other = false;
  const auto report = nlohmann::json::parse(check.out);
  for (const auto& f : report["findings"]) {
    encoding |= f["code"] == "E-ENCODING" && f["location"]["line"] == 4 && f["location"]["column"] == 15 &&
                f["location"]["file"].get<std::string>().find("latin1.ds") != std::string::npos;
    other |= f["code"] == "W-FIELD-UNKNOWN" && f["location"]["file"].get<std::string>().find("good.ds") != std::string::npos;
  }
  EXPECT_TRUE(encoding) << check.out;
  EXPECT_TRUE(other) << check.out;  // the other file is checked as usual

  // what reaches a writer is UTF-8: each command writes, and what it writes reads as JSON
  for (const std::string& args :
       {"export " + tmp, "render " + tmp + " -f json", "query " + tmp + " findings --json", "query " + tmp + " entities q --json"}) {
    const Outcome run = ds(args);
    EXPECT_EQ(run.code, 0) << args;
    EXPECT_TRUE(nlohmann::json::accept(run.out)) << args << ": " << run.out.substr(0, 200);
  }
  EXPECT_NE(ds("export " + tmp).out.find("E-ENCODING"), std::string::npos);
  EXPECT_NE(ds("query " + tmp + " findings --json").out.find("E-ENCODING"), std::string::npos);
  const Outcome svg = ds("render " + tmp + " CL_Q -f svg");
  EXPECT_EQ(svg.code, 0);
  EXPECT_NE(svg.out.find("<svg"), std::string::npos);
  std::filesystem::remove_all(tmp);
}

// SREQ-00002-1: a diagram is not drawn of a file it reads that does not parse (DS-433): a table with E-SYNTAX in its
// file drew a blank line and exited 0
TEST_F(TestQualification, ADiagramIsNotDrawnOfAFileItReadsThatDoesNotParse) {
  const std::string tmp = scratch("ds-unparsed");
  const auto write = [&tmp](const std::string& name, const std::string& text) { std::ofstream(tmp + "/" + name) << text; };
  const std::string design = "package p {\n  module m {\n    class C {\n      + n: int\n    }\n  }\n}\n";
  const std::string diagrams =
      "diagram CL_P {\n  kind: class\n  include: p@m::*\n}\n\ndiagram TB_P {\n  kind: table\n  include: p@m::C\n}\n";
  write("p.ds", design);
  write("d.ds", diagrams);
  EXPECT_EQ(ds("render " + tmp + " CL_P -f text").code, 0);  // it reads whole: drawn
  // the file of what it draws does not parse: the finding, as ds check writes it, and nothing drawn
  write("p.ds", "package p {\n  module m {\n    class C {\n      + n: int\n      + bad bad bad\n    }\n  }\n}\n");
  for (const std::string& format : {"text", "svg", "ir"}) {
    const Outcome run = ds("render " + tmp + " CL_P -f " + format, true);
    EXPECT_EQ(run.code, 1) << format;
    EXPECT_NE(run.out.find("p.ds:5:7  E-SYNTAX"), std::string::npos) << format << ": " << run.out;  // the wrong line (DS-614)
    EXPECT_EQ(run.out.find("<svg"), std::string::npos) << format;                                   // nothing drawn
  }
  // the diagram's own file does not parse
  write("p.ds", design);
  write("d.ds", "diagram TB_P {\n  kind: table\n  include p@m::C\n}\n");
  const Outcome own = ds("render " + tmp + " TB_P -f text", true);
  EXPECT_EQ(own.code, 1);
  EXPECT_NE(own.out.find("d.ds:3:3  E-SYNTAX"), std::string::npos) << own.out;
  // a block left open loses the next diagram: it is not found, and why may be the file that did not parse
  write("d.ds", "diagram CL_P {\n  kind: class\n  include: p@m::*\n\ndiagram TB_P {\n  kind: table\n  include: p@m::C\n}\n");
  const Outcome lost = ds("render " + tmp + " TB_P -f text", true);
  EXPECT_EQ(lost.code, 1);
  EXPECT_NE(lost.out.find("TB_P is not found"), std::string::npos) << lost.out;
  EXPECT_NE(lost.out.find("E-SYNTAX"), std::string::npos) << lost.out;
  // a file it does not read stops nothing
  write("d.ds", diagrams);
  write("z.ds", "package z {\n  module y {\n    class W {\n      + bad bad\n    }\n  }\n}\n");
  const Outcome apart = ds("render " + tmp + " CL_P -f text");
  EXPECT_EQ(apart.code, 0) << apart.out;
  std::filesystem::remove_all(tmp);
}

// @verifies SVER-00003-2
TEST_F(TestQualification, ArtefactsAreLinkedByRevision) {
  const auto exported = nlohmann::json::parse(ds("export " + examples("artefacts")).out);
  bool refines = false, verifies = false, realises = false;
  for (const auto& r : exported["relations"]) {
    refines |= r["kind"] == "refines" && r["from"] == "REQ-00001-2" && r["to"] == "SREQ-00001-2";
    verifies |= r["kind"] == "verifies" && r["from"] == "VER-00001-3" && r["to"] == "REQ-00001-2";
    realises |= r["kind"] == "satisfies" && r["from"] == "workshop@repairs::Bench" && r["to"] == "REQ-00001-2";
  }
  EXPECT_TRUE(refines);
  EXPECT_TRUE(verifies);
  EXPECT_TRUE(realises);
  // an HLD box realises a requirement the same way (revision 2)
  const auto packages = nlohmann::json::parse(ds("export " + examples("packages")).out);
  bool box = false;
  for (const auto& r : packages["relations"]) box |= r["kind"] == "satisfies" && r["from"] == "app@core" && r["to"] == "SREQ-00001-1";
  EXPECT_TRUE(box);
}

// SREQ-00004-1: behaviour bound to its subject and checked against it
// @verifies SVER-00004-2
TEST_F(TestQualification, BehaviourIsBoundToItsSubjectAndChecked) {
  const auto exported = nlohmann::json::parse(ds("export " + examples("behaviour")).out);
  bool bound = false, expands = false;
  for (const auto& r : exported["relations"]) {
    bound |= r["kind"] == "behaviour-of" && r["from"] == "ds@ds::Checker::run::sequence" && r["to"] == "ds@ds::Checker::run";
    expands |= r["kind"] == "expands-to" && r["to"] == "ds@ds::Checker::resolveReference::sequence";
  }
  EXPECT_TRUE(bound);
  EXPECT_TRUE(expands);
  const Outcome check = ds("check " + examples("behaviour"));
  EXPECT_NE(check.out.find("E-MSG-ARITY"), std::string::npos);
  EXPECT_NE(check.out.find("W-ACTION-UNDECLARED"), std::string::npos);
}

// SREQ-00005-1: any selection drawn as SVG and as text, adapting to a width
// @verifies SVER-00005-4
TEST_F(TestQualification, ASelectionIsDrawnAsSvgAndAsTextToAWidth) {
  const Outcome svg = ds("render " + examples("static") + " CL_Package_ds -f svg");
  EXPECT_EQ(svg.out.rfind("<svg", 0), 0u);
  EXPECT_NE(svg.out.find("data-id=\"ds@ds::Model\""), std::string::npos);
  const Outcome wide = ds("render " + examples("static") + " CL_Package_ds -f text");
  const Outcome narrow = ds("render " + examples("static") + " CL_Package_ds -f text -w 80");
  EXPECT_GT(widest(wide.out), 80);
  EXPECT_LE(widest(narrow.out), 80);
  EXPECT_NE(narrow.out.find("Model"), std::string::npos);
}

// SREQ-00006-1: the model exported for other tools, the drawing as the family's IR
// @verifies SVER-00006-1
TEST_F(TestQualification, TheModelAndTheDrawingsAreExported) {
  const auto exported = nlohmann::json::parse(ds("export " + examples("static")).out);
  EXPECT_TRUE(exported.contains("entities") && exported.contains("relations") && exported.contains("findings"));
  const auto ir = nlohmann::json::parse(ds("render " + examples("static") + " CL_Values -f ir").out);
  EXPECT_EQ(ir["ir"], 1);
  EXPECT_FALSE(ir["nodes"].empty());
}

// SREQ-00013-1: the whole model laid out once, nested, in two variants, for a viewer that zooms
// @verifies SVER-00014-2
TEST_F(TestQualification, TheWholeModelIsLaidOutOnceForAViewer) {
  const Outcome run = ds("render " + examples("static") + " -f json");
  EXPECT_EQ(run.code, 0);
  const auto scene = nlohmann::json::parse(run.out);
  ASSERT_FALSE(scene["nodes"].empty());
  std::map<std::string, size_t> column;  // the document names its columns
  for (size_t i = 0; i < scene["fields"]["node"].size(); ++i) column[scene["fields"]["node"][i]] = i;
  const auto& nodes = scene["nodes"];
  int nested = 0;
  for (const auto& n : nodes) {
    const int parent = n[column["parent"]];
    if (parent < 0 || n[column["kind"]] == "interface") continue;
    const auto& b = n[column["full"]];
    const auto& p = nodes[static_cast<size_t>(parent)][column["full"]];
    EXPECT_TRUE(b[0] >= p[0] && b[1] >= p[1] && b[0].get<double>() + b[2].get<double>() <= p[0].get<double>() + p[2].get<double>() + 1)
        << n[column["id"]];
    ++nested;
  }
  EXPECT_GT(nested, 10);
  EXPECT_EQ(scene["lean_world"].size(), 4u);
  EXPECT_TRUE(scene["links"].is_array() && scene["diagrams"].is_array());  // what joins the boxes, and where they are drawn
}

// SREQ-00013-1: the viewer is one page ds writes, with the scene inside, that a browser opens as it is
// @verifies SVER-00015-2
TEST_F(TestQualification, TheViewerIsOnePageWithTheWholeModelInside) {
  const Outcome run = ds("render " + examples("static"));
  EXPECT_EQ(run.code, 0);
  EXPECT_EQ(run.out.rfind("<!doctype html>", 0), 0u);
  EXPECT_NE(run.out.find("static \u00b7 DriftSpec"), std::string::npos);
  const Outcome scene = ds("render " + examples("static") + " -f json");
  const auto at = run.out.find("const PACKED='");
  ASSERT_NE(at, std::string::npos);  // the scene travels packed inside the page
  EXPECT_GT(run.out.find('\'', at + 14), at + 100);
  // the whole viewer costs less than the scene unpacked plus its code: 120 KiB since driftcore v0.3.17 grew the viewer
  // (DS-1356; 112 KiB after the high level's perspectives, DS-952). The core's placer travels packed beside the
  // scene, a resource of its own, not the viewer's code: it is not counted there, and it is bounded on its own, 96 KiB
  // (REQ-00075-9, DS-1351)
  const auto placerAt = run.out.find("const PLACER='");
  ASSERT_NE(placerAt, std::string::npos);
  const std::size_t placer = run.out.find('\'', placerAt + 14) - placerAt - 14;
  EXPECT_LT(run.out.size() - placer, scene.out.size() + 120u * 1024u);
  EXPECT_LT(placer, 96u * 1024u);
}

// UC-00002-2: the report is one page with every requirement and every diagram the workspace draws (DS-197)
// @verifies SVER-00971-1
TEST_F(TestQualification, TheReportIsOnePageWithEveryRequirementAndEveryDiagram) {
  const Outcome run = ds("render " + examples("artefacts") + " -f report");
  EXPECT_EQ(run.code, 0);
  EXPECT_EQ(run.out.rfind("<!doctype html>", 0), 0u);
  std::size_t figures = 0, articles = 0;
  for (std::size_t at = run.out.find("<figure id=\"d-"); at != std::string::npos; at = run.out.find("<figure id=\"d-", at + 1)) ++figures;
  for (std::size_t at = run.out.find("<article id=\"r-"); at != std::string::npos; at = run.out.find("<article id=\"r-", at + 1))
    ++articles;
  const Outcome diagrams = ds("query " + examples("artefacts") + " diagrams");
  std::size_t listed = 0;
  for (std::size_t at = diagrams.out.find("diagram "); at != std::string::npos; at = diagrams.out.find("\ndiagram ", at + 1)) ++listed;
  EXPECT_EQ(figures, listed);  // every diagram drawn
  EXPECT_GE(articles, 10u);    // every requirement, constraint and use case of the corpus
  EXPECT_NE(run.out.find("<article id=\"r-SREQ-00001-2\""), std::string::npos);
}

// SREQ-00013-1: the viewer embeds into another document as one frame, in the reader's colours
// @verifies SVER-00015-2
TEST_F(TestQualification, TheViewerEmbedsAsAFrameInTheReadersColours) {
  const std::string dir = scratch("ds-theme"), tmp = dir + "/theme.css";
  std::ofstream(tmp) << ":root{--bg:#0e1116}";
  const Outcome run = ds("render " + examples("static") + " --embed --height 420 --css " + tmp);
  std::filesystem::remove_all(dir);
  EXPECT_EQ(run.code, 0);
  EXPECT_EQ(run.out.rfind("<iframe ", 0), 0u);
  EXPECT_NE(run.out.find("height:420px"), std::string::npos);
  EXPECT_NE(run.out.find("--bg:#0e1116"), std::string::npos);
  EXPECT_EQ(ds("render " + examples("static") + " --css /no/such.css").code, 2);  // a stylesheet that is not there is bad usage
}

// SREQ-00002-1: the findings, for a machine: each with its code, severity and location, then the counts
// @verifies SVER-00016-1
TEST_F(TestQualification, TheFindingsAreJsonForAMachine) {
  const Outcome run = ds("check " + examples("artefacts") + " --json");
  EXPECT_EQ(run.code, 1);  // the same exit as the text form: an error among the findings
  const auto doc = nlohmann::json::parse(run.out);
  ASSERT_FALSE(doc["findings"].empty());
  for (const auto& f : doc["findings"]) {
    EXPECT_TRUE(f.contains("code") && f.contains("severity") && f["location"].contains("line")) << f;
  }
  EXPECT_GT(doc["entities"].get<int>(), 0);
}

// SREQ-00013-1: a diagram named, the viewer opens framed on what it shows
// @verifies SVER-00017-1
TEST_F(TestQualification, TheViewerOpensFramedOnTheDiagramNamed) {
  const Outcome run = ds("render " + examples("static") + " CL_Values");
  EXPECT_EQ(run.code, 0);
  const auto start = run.out.find("const FOCUS=") + std::string("const FOCUS=").size();
  const auto focus = nlohmann::json::parse(run.out.substr(start, run.out.find(';', start) - start));
  EXPECT_FALSE(focus.empty());
  EXPECT_EQ(ds("render " + examples("static") + " NoSuchDiagram").code, 1);
}

// SREQ-00008-1: the grammar and its queries, for editors
// DS-618: an editor folds every block the grammar writes between braces and colours every word it
// reserves. Read from the grammar itself, so a block or a keyword added to it is told here, not found later in an editor.
// @verifies SVER-00008-2
TEST_F(TestQualification, EveryBlockOfTheGrammarFoldsAndEveryWordItReservesIsHighlighted) {
  std::ifstream in(std::string(DRIFTSPEC_SOURCE_DIR) + "/grammar/src/grammar.json");
  ASSERT_TRUE(in.good());
  const auto grammar = nlohmann::json::parse(in);
  const auto read = [](const std::string& query) {
    std::ifstream q(std::string(DRIFTSPEC_SOURCE_DIR) + "/grammar/queries/" + query);
    return std::string((std::istreambuf_iterator<char>(q)), std::istreambuf_iterator<char>());
  };
  const std::string folds = read("folds.scm"), highlights = read("highlights.scm");
  // the strings a rule writes itself, not through the rules it names
  std::function<void(const nlohmann::json&, std::set<std::string>&)> strings = [&](const nlohmann::json& r, std::set<std::string>& out) {
    if (r.value("type", "") == "STRING") out.insert(r["value"].get<std::string>());
    if (r.contains("members"))
      for (const auto& m : r["members"]) strings(m, out);
    if (r.contains("content")) strings(r["content"], out);
  };
  const std::regex word("[a-z][a-z-]*");
  int blocks = 0;
  for (const auto& [name, rule] : grammar["rules"].items()) {
    std::set<std::string> written;
    strings(rule, written);
    if (name[0] != '_' && written.count("{")) {
      ++blocks;
      EXPECT_NE(folds.find("(" + name + ")"), std::string::npos) << name << " is a block that folds.scm does not fold";
    }
    for (const auto& w : written)
      if (std::regex_match(w, word))
        EXPECT_NE(highlights.find("\"" + w + "\""), std::string::npos) << "'" << w << "' is reserved and highlights.scm does not colour it";
  }
  EXPECT_GE(blocks, 20);
}

// @verifies SVER-00008-2
TEST_F(TestQualification, TheGrammarShipsWithQueriesThatNameItsNodes) {
  std::ifstream types(std::string(DRIFTSPEC_SOURCE_DIR) + "/grammar/src/node-types.json");
  ASSERT_TRUE(types.good());
  const auto nodes = nlohmann::json::parse(types);
  std::set<std::string> named;
  for (const auto& n : nodes) {
    if (n.value("named", false)) named.insert(n["type"].get<std::string>());
  }
  for (const char* query : {"highlights.scm", "folds.scm"}) {
    std::ifstream q(std::string(DRIFTSPEC_SOURCE_DIR) + "/grammar/queries/" + query);
    ASSERT_TRUE(q.good()) << query;
    std::string raw((std::istreambuf_iterator<char>(q)), std::istreambuf_iterator<char>());
    std::string text;  // without the comment lines
    for (size_t at = 0; at < raw.size();) {
      const size_t end = raw.find('\n', at);
      const std::string line = raw.substr(at, end == std::string::npos ? std::string::npos : end - at);
      if (line.rfind(";", 0) != 0) text += line + "\n";
      at = end == std::string::npos ? raw.size() : end + 1;
    }
    const std::regex node(R"(\(([a-z_]+)[\s)])");
    for (auto it = std::sregex_iterator(text.begin(), text.end(), node); it != std::sregex_iterator(); ++it) {
      EXPECT_TRUE(named.count((*it)[1].str())) << query << " names a node the grammar does not define: " << (*it)[1].str();
    }
  }
}

// SREQ-00009-3: the static metamodel, with what is derived derived
// @verifies SVER-00009-2
TEST_F(TestQualification, TheStaticMetamodelIsModelledAndClassifiedByDerivation) {
  const auto exported = nlohmann::json::parse(ds("export " + examples("static")).out);
  std::map<std::string, nlohmann::json> by;
  for (const auto& e : exported["entities"]) by[e["id"]] = e;
  EXPECT_EQ(by["ds@ds::Check"]["fields"]["stereotypes"], "abstract");
  EXPECT_EQ(by["ds@ds::ScopedCheck"]["fields"]["stereotypes"], "abstract");
  EXPECT_EQ(by["ds@ds::Location"]["fields"]["stereotypes"], "value, equatable, ordered, printable");
  EXPECT_EQ(by["ds@ds::Repository<1>"]["fields"]["bound.T"], "Entity");
  EXPECT_EQ(by["ds@ds::Vector"]["fields"]["operators"], "==, +, *, []");
  bool owns = false, refs = false;
  for (const auto& r : exported["relations"]) {
    owns |= r["kind"] == "owns" && r["from"] == "ds@ds::Finding::location" && r.value("multiplicity", "") == "1";
    refs |= r["kind"] == "refs" && r["from"] == "ds@ds::ScopedCheck::scopes" && r.value("multiplicity", "") == "*";
  }
  EXPECT_TRUE(owns);
  EXPECT_TRUE(refs);
  // packages nest, every level adding its name with @, and the flat form reopens by path
  const auto packages = nlohmann::json::parse(ds("export " + examples("packages")).out);
  std::set<std::string> ids;
  for (const auto& e : packages["entities"]) ids.insert(e["id"]);
  EXPECT_TRUE(ids.count("app@core@model::Entity"));
  EXPECT_TRUE(ids.count("app@render@svg::Svg"));
  const auto diag = nlohmann::json::parse(ds("export " + examples("diag")).out);
  bool interface = false;
  for (const auto& e : diag["entities"]) interface |= e["id"] == "ds@cli" && e["kind"] == "interface";
  EXPECT_TRUE(interface);
}

// SREQ-00010-1: a diagram kind per view: class, requirement, sequence and state
// @verifies SVER-00010-2
TEST_F(TestQualification, EveryKindOfDiagramIsAViewOfTheModel) {
  const auto cl = nlohmann::json::parse(ds("render " + examples("static") + " CL_Model -f ir").out);
  EXPECT_EQ(cl["nodes"][0]["kind"], "container");
  const auto req = nlohmann::json::parse(ds("render " + examples("artefacts") + " REQ_Safety -f ir").out);
  bool requirement = false;
  for (const auto& n : req["nodes"]) requirement |= n["classifier"] == "requirement";
  EXPECT_TRUE(requirement);
  const auto seq = nlohmann::json::parse(ds("render " + examples("behaviour") + " SEQ_Run -f ir").out);
  bool lifeline = false;
  for (const auto& n : seq["nodes"]) lifeline |= n["kind"] == "lifeline";
  EXPECT_TRUE(lifeline);
  const auto state = nlohmann::json::parse(ds("render " + examples("behaviour") + " STM_Checker -f ir").out);
  bool stateBox = false;
  for (const auto& n : state["nodes"]) stateBox |= n["classifier"] == "state";
  EXPECT_TRUE(stateBox);
  EXPECT_FALSE(state["edges"].empty());
}

// SREQ-00002-1: a path that is not a workspace is bad usage on every command, the same way
// @verifies SVER-00002-7
// @verifies SVER-00022-2
TEST_F(TestQualification, EveryCommandTreatsAPathThatIsNoWorkspaceAsBadUsage) {
  const std::string tmp = scratch("ds-nowhere");
  std::filesystem::create_directories(tmp + "/empty");
  for (const std::string& path : {std::string("/nonexistent/workspace"), tmp + "/empty"}) {
    EXPECT_EQ(ds("check " + path).code, 2) << path;
    EXPECT_EQ(ds("export " + path).code, 2) << path;
    EXPECT_EQ(ds("render " + path).code, 2) << path;
    EXPECT_EQ(ds("query " + path + " diagrams").code, 2) << path;
  }
  std::filesystem::remove_all(tmp);
}

// SREQ-00002-1: a path that is not a workspace is a command line to correct, not a design with errors
// @verifies SVER-00002-7
// @verifies SVER-00022-2
TEST_F(TestQualification, CheckingAPathThatIsNoWorkspaceIsBadUsage) {
  EXPECT_EQ(ds("check /nonexistent/workspace").code, 2);
  EXPECT_EQ(ds("check " + examples("static")).code, 1);  // its oracle carries errors: the design fails, exit 1
}

// SREQ-00018-2: input the tool cannot use is said on stderr with the code of bad input, never an abort; and a
// design nested far deeper than any written by hand is still read (DS-279)
// @verifies SVER-00022-2
TEST_F(TestQualification, InputThatCannotBeReadIsBadUsageAndDeepNestingIsRead) {
  const std::string tmp = scratch("ds-input");
  std::filesystem::create_directories(tmp + "/unreadable");
  std::filesystem::create_directories(tmp + "/deep");
  std::ofstream(tmp + "/unreadable/a.ds") << "package p { }\n";
  std::filesystem::permissions(tmp + "/unreadable/a.ds", std::filesystem::perms::none);
  // as root every file can be read, and on Windows no permission takes reading away: then nothing to try
  if (!std::ifstream(tmp + "/unreadable/a.ds").good()) {
    EXPECT_EQ(ds("check " + tmp + "/unreadable").code, 2);
  }
  // 400 blocks, the package and 399 requirements, are read; one more is refused (it was 3,000,
  // which crashed on a 1 MB stack and under the sanitizers)
  const auto write = [&tmp](int requirements) {
    std::ofstream deep(tmp + "/deep/a.ds");
    deep << "package q {\n";
    for (int i = 0; i < requirements; ++i) deep << "requirement REQ-" << 10000 + i << "-1 {\n title: The x shall y\n";
    for (int i = 0; i < requirements; ++i) deep << "}\n";
    deep << "}\n";
  };
  write(399);
  EXPECT_EQ(ds("check " + tmp + "/deep").code, 0);
  write(400);
  EXPECT_EQ(ds("check " + tmp + "/deep").code, 1);
  std::filesystem::permissions(tmp + "/unreadable/a.ds", std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
  std::filesystem::remove_all(tmp);
}

// SREQ-00011-1: an identity the model does not declare is no empty answer: it fails, and names what was meant
// @verifies SVER-00012-2
TEST_F(TestQualification, AnIdentityTheModelDoesNotDeclareIsAnError) {
  const Outcome unknown = ds("query " + examples("artefacts") + " relations Bench");
  EXPECT_EQ(unknown.code, 1);
  EXPECT_EQ(ds("query " + examples("artefacts") + " relations").code, 1);  // the identity is not optional
  const Outcome hint = ds("query " + examples("artefacts") + " relations Bench --json");
  const auto answer = nlohmann::json::parse(hint.out);
  ASSERT_EQ(answer.size(), 1u);
  EXPECT_EQ(answer[0]["kind"], "error");
  EXPECT_NE(answer[0]["detail"].get<std::string>().find("workshop@repairs::Bench"), std::string::npos);
  EXPECT_EQ(nlohmann::json::parse(ds("query " + examples("artefacts") + " weather --json").out)[0]["kind"], "error");
}

// SREQ-00014-1: the tool carries its manual: how each kind is written, what each code means, the exit codes
// SREQ-00018-2: the tool says its version, and the version is the one its export carries (DS-278)
// @verifies SVER-00022-2
TEST_F(TestQualification, TheToolSaysItsVersion) {
  const Outcome said = ds("--version");
  EXPECT_EQ(said.code, 0);
  ASSERT_EQ(said.out.rfind("ds ", 0), 0U) << said.out;
  const std::string version = said.out.substr(3, said.out.find_last_not_of("\n") - 2);
  const Outcome exported = ds("export " + examples("states"));
  EXPECT_EQ(nlohmann::json::parse(exported.out)["version"], version);
}

// @verifies SVER-00018-1
// @verifies SVER-00022-2
TEST_F(TestQualification, TheToolCarriesItsManual) {
  const Outcome index = ds("manual");
  EXPECT_EQ(index.code, 0);
  EXPECT_NE(index.out.find("Kinds you write"), std::string::npos);
  const Outcome kind = ds("manual sequence --json");
  EXPECT_EQ(kind.code, 0);
  EXPECT_NE(nlohmann::json::parse(kind.out)["kind"]["example"].get<std::string>().find("sequence "), std::string::npos);
  EXPECT_NE(ds("manual E-SYNTAX").out.find("What to do:"), std::string::npos);
  EXPECT_EQ(ds("manual weather").code, 1);
  for (const char* command : {"check", "export", "render", "query"})
    EXPECT_NE(ds(std::string(command) + " --help").out.find("Exit codes:"), std::string::npos) << command;
}

// SREQ-00011-1: questions about the model answered by identity, so one answer leads to the next
// @verifies SVER-00012-2
TEST_F(TestQualification, AQuestionAboutTheModelIsAnsweredByIdentity) {
  const Outcome diagrams = ds("query " + examples("artefacts") + " diagrams");
  EXPECT_EQ(diagrams.code, 0);
  EXPECT_NE(diagrams.out.find("diagram  REQ_Safety  requirement"), std::string::npos);
  const Outcome relations = ds("query " + examples("artefacts") + " relations SREQ-00001-2 --json");
  bool refinedBy = false;
  for (const auto& a : nlohmann::json::parse(relations.out)) refinedBy |= a["kind"] == "refines" && a["detail"] == "<-";
  EXPECT_TRUE(refinedBy);
  // each relation says its two ends, as the model holds them: what refines the requirement is from, it is to (DS-445)
  bool ends = true;
  for (const auto& a : nlohmann::json::parse(relations.out)) {
    const bool in = a["detail"] == "<-";
    const std::string other = a["id"].get<std::string>();
    const std::string asked = "SREQ-00001-2";
    ends = ends && a.value("to", std::string()) == (in ? asked : other) && a.value("from", std::string()) == (in ? other : asked);
  }
  EXPECT_TRUE(ends);
  // and no other answer carries them
  const Outcome listed = ds("query " + examples("artefacts") + " diagrams --json");
  for (const auto& a : nlohmann::json::parse(listed.out)) EXPECT_FALSE(a.contains("from") || a.contains("to"));
  // the answer names an identity that the next question takes
  const Outcome artefacts = ds("query " + examples("artefacts") + " artefacts workshop@repairs::Bench");
  EXPECT_NE(artefacts.out.find("satisfies  REQ-00001-2"), std::string::npos);
  EXPECT_NE(artefacts.out.find("verified-by  VER-"), std::string::npos);
  const Outcome shows = ds("query " + examples("artefacts") + " shows CL_Bench");
  EXPECT_NE(shows.out.find("class  workshop@repairs::Bench"), std::string::npos);
  EXPECT_EQ(ds("query " + examples("artefacts") + " weather").code, 1);
}

// SREQ-00012-1: the language is formal: every oracle corpus means exactly the findings it marks with // !, and
// what is not yet written exactly the coverage it marks with // ? (DS-216)
// SREQ-00012-1: what examples/ shows a newcomer is a design written as it should be: no finding (DS-282)
// @verifies SVER-00013-2
TEST_F(TestQualification, EveryExampleANewcomerIsShownChecksClean) {
  int examples = 0;
  for (const auto& dir : std::filesystem::directory_iterator(std::string(DRIFTSPEC_EXAMPLES_DIR))) {
    if (!dir.is_directory()) continue;
    ++examples;
    const Outcome checked = ds("check " + dir.path().string());
    EXPECT_EQ(checked.code, 0) << dir.path();
    EXPECT_NE(checked.out.find(" 0 findings"), std::string::npos) << dir.path() << "\n" << checked.out;
  }
  EXPECT_GE(examples, 1);
}

// SREQ-00012-1 (DS-630): what a corpus means is the count of each code at each line it marks, not the set of codes
// it names. A mark is about its own line; one alone on its line is about the next line that is not a comment. `CODE x2`
// says a line has it twice. A finding on another line than its mark, or one more than marked, fails.
// @verifies SVER-00013-2
TEST_F(TestQualification, EveryCorpusMeansExactlyTheFindingsItMarks) {
  const std::regex mark(R"(([EW]-[A-Z][A-Z-]*[A-Z])(?: x(\d+))?)");
  const std::regex checked(R"(^(\S+?):(\d+):\d+\s+([EW]-[A-Z][A-Z-]+)\s)");
  const std::regex covered(R"(^([EW]-[A-Z][A-Z-]+)\s+(\S+?):(\d+):\d+)");
  using Where = std::tuple<std::string, int, std::string>;  // file, line, code
  int corpora = 0;
  for (const auto& dir : std::filesystem::directory_iterator(std::string(DRIFTSPEC_CORPUS_DIR))) {
    if (!dir.is_directory()) continue;
    ++corpora;
    std::map<Where, int> marked, reported, markedCoverage, reportedCoverage;
    for (const auto& f : std::filesystem::recursive_directory_iterator(dir.path())) {
      if (f.path().extension() != ".ds") continue;
      std::ifstream in(f.path());
      std::vector<std::string> lines;
      for (std::string line; std::getline(in, line);) lines.push_back(line);
      const auto comment = [&lines](std::size_t i) {
        const auto first = lines[i].find_first_not_of(" \t");
        return first != std::string::npos && lines[i].compare(first, 2, "//") == 0;
      };
      for (std::size_t i = 0; i < lines.size(); ++i) {
        std::size_t at = i;  // a mark alone on its line is about the next line that is not a comment
        if (comment(i))
          for (std::size_t j = i + 1; j < lines.size(); ++j)
            if (lines[j].find_first_not_of(" \t") != std::string::npos && !comment(j)) {
              at = j;
              break;
            }
        for (const auto& [sign, into] :
             {std::make_pair(std::string("// !"), &marked), std::make_pair(std::string("// ?"), &markedCoverage)}) {
          const auto from = lines[i].find(sign);
          if (from == std::string::npos) continue;
          for (std::sregex_iterator it(lines[i].begin() + static_cast<long>(from), lines[i].end(), mark), end; it != end; ++it)
            (*into)[{f.path().generic_string(), static_cast<int>(at) + 1, (*it)[1].str()}] +=
                (*it)[2].matched ? std::stoi((*it)[2].str()) : 1;
        }
      }
    }
    std::istringstream coverage(ds("query " + dir.path().string() + " coverage").out);
    for (std::string line; std::getline(coverage, line);) {
      std::smatch m;
      if (std::regex_search(line, m, covered)) ++reportedCoverage[{m[2].str(), std::stoi(m[3].str()), m[1].str()}];
    }
    std::istringstream out(ds("check " + dir.path().string()).out);
    for (std::string line; std::getline(out, line);) {
      std::smatch m;
      if (std::regex_search(line, m, checked)) ++reported[{m[1].str(), std::stoi(m[2].str()), m[3].str()}];
    }
    const auto said = [](const std::map<Where, int>& has, const std::map<Where, int>& wants) {
      std::string text;
      for (const auto& [where, n] : has) {
        const auto it = wants.find(where);
        if (it == wants.end() || it->second != n)
          text += "\n  " + std::get<0>(where) + ":" + std::to_string(std::get<1>(where)) + " " + std::get<2>(where) + " x" +
                  std::to_string(n) + " (the other side: x" + std::to_string(it == wants.end() ? 0 : it->second) + ")";
      }
      return text;
    };
    EXPECT_EQ(reportedCoverage, markedCoverage)
        << dir.path().filename() << " (coverage) reported:" << said(reportedCoverage, markedCoverage)
        << "\nmarked:" << said(markedCoverage, reportedCoverage);
    EXPECT_EQ(reported, marked) << dir.path().filename() << " reported:" << said(reported, marked) << "\nmarked:" << said(marked, reported);
  }
  EXPECT_GE(corpora, 5);
}

// DS-630: driftspec's own design checks with no finding, and stays so: the ratchet at zero. A warning in the
// design is a change of this test, said in review, not a line in CI's output nobody reads.
// @verifies SVER-00013-2
TEST_F(TestQualification, DriftspecsOwnDesignChecksWithNoFinding) {
  const Outcome checked = ds("check " + std::string(DRIFTSPEC_SOURCE_DIR) + "/design");
  EXPECT_EQ(checked.code, 0) << checked.out;
  EXPECT_NE(checked.out.find(" 0 findings"), std::string::npos) << checked.out;
}

// SREQ-00005-1, DS-350: the text drawing of a large class diagram stays within bounded memory. A cell once took 72
// bytes and every gap a row per edge crossing it, so 400 classes took 14 GB and a machine down; with compact cells
// they took 2 GB, and with lanes kept only for turning edges 0.55 GB. The drawing runs under a 3 GB address-space
// cap, so a regression fails here instead
// @verifies SVER-00005-4
TEST_F(TestQualification, ALargeClassDiagramIsDrawnAsTextWithinBoundedMemory) {
#ifdef _WIN32
  GTEST_SKIP() << "the peak of a child process is read with getrusage";
#else
  const std::string tmp = scratch("ds-text-memory");
  std::ofstream ws(tmp + "/big.ds");
  ws << "package big {\n  module m {\n";
  for (int i = 0; i < 400; ++i) {
    ws << "    class C" << i << (i > 0 ? " : C" + std::to_string((i - 1) / 3) : "") << " {\n      - owns next: C" << (i + 1) % 400
       << "\n      + run(a: int) -> C" << (i + 7) % 400 << "\n    }\n";
  }
  ws << "  }\n}\ndiagram CL_Big {\n  kind: class\n  include: big@*\n}\n";
  ws.close();
  const std::string command =
      "ulimit -v 3145728; exec \"" + std::string(DRIFTSPEC_DS_BIN) + "\" render \"" + tmp + "\" CL_Big -f text > /dev/null 2>&1";
  const int status = std::system(command.c_str());
  EXPECT_TRUE(WIFEXITED(status) && WEXITSTATUS(status) == 0) << "the drawing did not finish under the 3 GB cap";
  rusage usage{};
  ::getrusage(RUSAGE_CHILDREN, &usage);
#ifdef __APPLE__
  const long peakKb = usage.ru_maxrss / 1024;  // macOS gives ru_maxrss in bytes, and ignores `ulimit -v` (DS-513)
#else
  const long peakKb = usage.ru_maxrss;  // Linux gives it in KB
#endif
  EXPECT_LT(peakKb, 1024L * 1024L) << "peak " << peakKb / 1024 << " MB";
  std::filesystem::remove_all(tmp);
#endif
}

// CST-00001-4: every command within its budget of instructions on a hundred classes, with behaviours and diagrams, in a
// Release build (DDEV-1655: counted, not timed, so the answer is the same on a loaded runner)
// @verifies SVER-00011-4
TEST_F(TestQualification, AHundredClassesCheckAndDrawWithinTheirInstructionBudgets) {
#ifdef DS_EVIDENCE_BUILD
  // DS-480: the evidence build is -O0 and instrumented; what it executes says nothing of the product's Release build.
  // cpp-test counts it.
  GTEST_SKIP() << "the evidence build counts no budget; cpp-test counts it";
#endif
  const std::string tmp = scratch("ds-perf");
  drift::ds::test::HundredClasses::write(tmp + "/big.ds");  // CST-00001-4's workspace, shared with VER-01656-1's
  // each command's budget, in instructions of the whole ds process (and the shell that starts it): half again what it
  // executed on a development machine (DDEV-1655, i5-10600K: 32.8, 42.5, 123.1, 30.8 and 80.7 million), a
  // margin for another processor's library routines; drawing the whole model, 135 million since driftcore v0.3.17 deflates
  // the viewer's grown code on every render (DS-1356; driftcore packs it once in DS-1357)
  const std::map<std::string, std::uint64_t> budgets = {{"check", 50'000'000},
                                                        {"export", 65'000'000},
                                                        {"render CL_Big", 185'000'000},
                                                        {"render SEQ_Run", 50'000'000},
                                                        {"render", 135'000'000}};
  std::string skipped;
  for (const std::string& args :
       {"check " + tmp, "export " + tmp, "render " + tmp + " CL_Big -f svg", "render " + tmp + " SEQ_Run -f svg", "render " + tmp}) {
    std::string command = args.substr(0, args.find(' '));
    if (const auto diagram = args.find(" -f svg"); diagram != std::string::npos)
      command += " " + args.substr(args.rfind(' ', diagram - 1) + 1, diagram - args.rfind(' ', diagram - 1) - 1);
    Outcome run;
    const drift::ds::test::BudgetCount counted = drift::ds::test::Budget::count([&] { run = ds(args); });
    EXPECT_FALSE(run.out.empty()) << command;
    EXPECT_LT(counted.seconds, drift::ds::test::Budget::kHangSeconds) << command << " hung: " << counted.seconds << " s";
    if (const std::string why = drift::ds::test::Budget::whyNot(counted); !why.empty()) {
      skipped = why;
      continue;
    }
    RecordProperty(command, std::to_string(counted.instructions));
    EXPECT_LT(counted.instructions, budgets.at(command)) << command << " executed " << counted.instructions << " instructions";
  }
  std::filesystem::remove_all(tmp);
  if (!skipped.empty()) GTEST_SKIP() << skipped;
}

}  // namespace
