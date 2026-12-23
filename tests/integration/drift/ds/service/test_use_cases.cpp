// @verifies VER-00281-1
#include <gtest/gtest.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/service/UseCases.hpp"

namespace {

namespace fs = std::filesystem;
using drift::ds::service::Request;

const std::string kGolden = std::string(DRIFTSPEC_SOURCE_DIR) + "/tests/system/python/golden";

/// Whether two selections hold the same steps: Selection says which it has, step by step.
bool same(const drift::ds::check::Selection& a, const drift::ds::check::Selection& b) {
  using drift::ds::check::Step;
  for (const Step step :
       {Step::Linker, Step::Behaviour, Step::Derivation, Step::Failures, Step::Interfaces, Step::UseCases, Step::Diagrams, Step::Scenarios,
        Step::FailureChecks, Step::Structure, Step::Dependencies, Step::Rules, Step::Levels, Step::States, Step::Order})
    if (a.has(step) != b.has(step)) return false;
  return true;
}

std::string read(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::stringstream text;
  text << in.rdbuf();
  return text.str();
}

/// A text as test_golden.py pins a document over 256 KiB: its sha256 in hex, two spaces, its size in bytes (FIPS 180-4).
std::string sha256Line(const std::string& text) {
  static const uint32_t k[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
      0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
      0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
      0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
      0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
      0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::string m = text;
  const uint64_t bits = static_cast<uint64_t>(text.size()) * 8;
  m += static_cast<char>(0x80);
  while (m.size() % 64 != 56) m += '\0';
  for (int i = 7; i >= 0; --i) m += static_cast<char>((bits >> (i * 8)) & 0xff);
  const auto rot = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
  for (size_t at = 0; at < m.size(); at += 64) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
      w[i] = (uint32_t(uint8_t(m[at + 4 * i])) << 24) | (uint32_t(uint8_t(m[at + 4 * i + 1])) << 16) |
             (uint32_t(uint8_t(m[at + 4 * i + 2])) << 8) | uint32_t(uint8_t(m[at + 4 * i + 3]));
    for (int i = 16; i < 64; ++i) {
      const uint32_t s0 = rot(w[i - 15], 7) ^ rot(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const uint32_t s1 = rot(w[i - 2], 17) ^ rot(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      const uint32_t t1 = hh + (rot(e, 6) ^ rot(e, 11) ^ rot(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      const uint32_t t2 = (rot(a, 2) ^ rot(a, 13) ^ rot(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g;
      g = f;
      f = e;
      e = d + t1;
      d = c;
      c = b;
      b = a;
      a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += hh;
  }
  std::string hex;
  char part[9];
  for (uint32_t v : h) {
    std::snprintf(part, sizeof part, "%08x", v);
    hex += part;
  }
  return hex + "  " + std::to_string(text.size()) + " bytes\n";
}

/// The use cases over the workspaces the goldens pin (DS-407): each describes into a sink what its door writes today.
class TestUseCases : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  /// A golden workspace loaded as ds loads it for a command: from the workspaces' folder, by its name, so every path
  /// reads as the golden files wrote it.
  drift::ds::model::Model load(const std::string& ws, drift::ds::api::Output output, const std::string& diagram = "") const {
    const fs::path here = fs::current_path();
    fs::current_path(kGolden + "/workspaces");
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::model::Model model = drift::ds::api::Api(metamodel).load(parser.parseDirectory(ws), output, diagram);
    fs::current_path(here);
    return model;
  }

  /// What a use case describes into the JSON sink its door uses, with the line the door ends it with, the version as
  /// the goldens mask it.
  std::string described(const std::string& name, const drift::ds::model::Model& model, const Request& request, bool pretty) const {
    const auto sink = drift::core::emit::SinkFactory::json(pretty);
    drift::ds::service::UseCaseFactory(metamodel).of(name)->run(model, request, *sink);
    const std::string text = sink->result() + "\n";
    const std::string version = metamodel.version();
    std::string masked = text;
    for (std::size_t at = masked.find(version); !version.empty() && at != std::string::npos; at = masked.find(version, at + 9))
      masked.replace(at, version.size(), "<version>");
    return masked;
  }

  /// What see-design hands the text sink the command line lends it for a drawing or the page, the version masked.
  std::string seen(const drift::ds::model::Model& model, const Request& request) const {
    const auto sink = drift::core::emit::SinkFactory::text();
    drift::ds::service::UseCaseFactory(metamodel).of("see-design")->run(model, request, *sink);
    std::string text = sink->result();
    const std::string version = metamodel.version();
    for (std::size_t at = text.find(version); !version.empty() && at != std::string::npos; at = text.find(version, at + 9))
      text.replace(at, version.size(), "<version>");
    return text;
  }

  drift::ds::service::Outcome outcome(const std::string& name, const drift::ds::model::Model& model, const Request& request) const {
    const auto sink = drift::core::emit::SinkFactory::json(false);
    return drift::ds::service::UseCaseFactory(metamodel).of(name)->run(model, request, *sink);
  }
};

TEST_F(TestUseCases, EachUseCaseDescribesWhatItsDoorWritesByteForByte) {
  // the questions the goldens ask of each workspace (test_golden.py's QUESTIONS)
  const std::map<std::string, std::vector<std::pair<std::string, std::string>>> questions = {
      {"design",
       {{"diagrams", ""},
        {"entities", "driftspec@drift@ds::check"},
        {"relations", "driftspec@drift@ds::check::Checker"},
        {"artefacts", "driftspec@drift@ds::check::Checker"},
        {"behaviours", "driftspec@drift@ds::check::Checker"},
        {"shows", "CL_CheckNamespace"},
        {"findings", ""},
        {"coverage", ""},
        {"coupling", ""}}},
      {"kinds",
       {{"diagrams", ""},
        {"entities", "hola"},
        {"relations", "hola@core::Greeter"},
        {"artefacts", "hola@core::Greeter"},
        {"behaviours", "hola@core::Greeter"},
        {"shows", "CL_Hola"},
        {"findings", ""},
        {"coverage", ""},
        {"coupling", ""},
        {"failures", "hola@core::Greeter::greet"}}},
      {"small",
       {{"diagrams", ""},
        {"entities", "p"},
        {"relations", "p@m::Leaf"},
        {"artefacts", "p@m::Leaf"},
        {"behaviours", "p@m::Leaf"},
        {"shows", "CL_Small"},
        {"findings", ""},
        {"coverage", ""},
        {"coupling", ""}}},
  };
  std::size_t compared = 0;
  // a golden file kept whole (one over 256 KiB is pinned by its hash, and left to test_golden.py)
  const auto against = [&compared](const fs::path& file, const std::string& got) {
    if (!fs::exists(file)) return;
    ++compared;
    EXPECT_EQ(got, read(file)) << file;
  };
  for (const auto& [ws, asked] : questions) {
    const fs::path expected = kGolden + "/expected/" + ws;
    against(expected / "report.json", described("check-design", load(ws, drift::ds::api::Output::Findings), {}, true));
    against(expected / "export.json", described("hand-model", load(ws, drift::ds::api::Output::Model), {}, true));
    against(expected / "scene.json", described("see-design", load(ws, drift::ds::api::Output::Viewer), {{{"format", "json"}}}, true));
    const drift::ds::model::Model answers = load(ws, drift::ds::api::Output::Answers);
    for (const auto& [question, subject] : asked) {
      const std::string file = question + (subject.empty() ? "" : "-" + std::regex_replace(subject, std::regex("[^A-Za-z0-9_.-]+"), "_"));
      Request request{{{"question", question}}};
      if (!subject.empty()) request.arguments["subject"] = subject;
      against(expected / "answers" / (file + ".json"), described("ask-model", answers, request, false));
    }
    for (const auto& entry : fs::directory_iterator(expected / "diagrams")) {
      const std::string name = entry.path().filename().string();
      for (const std::string format : {"layout", "cells"}) {
        const std::string suffix = format == "layout" ? ".layout.json" : ".cells.txt";
        if (name.size() <= suffix.size() || name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
        const std::string diagram = name.substr(0, name.size() - suffix.size());
        against(entry.path(), described("see-design", load(ws, drift::ds::api::Output::Drawing, diagram),
                                        {{{"format", format}, {"diagram", diagram}}}, false));
      }
    }
  }
  EXPECT_GT(compared, 40u);  // every document kept whole, of the three workspaces
}

TEST_F(TestUseCases, EachUseCaseEndsInAnOutcomeItsUseCaseDeclares) {
  // the outcomes design/usecases.ds declares, by use case; the door's own (bad-usage, no-workspace) are left to it
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const drift::ds::model::Model design = drift::ds::api::Api(metamodel).load(
      parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design"), drift::ds::api::Output::Model);
  const std::map<std::string, std::string> uc = {{"check-design", "UC-00001-1"},   {"see-design", "UC-00002-2"},
                                                 {"ask-model", "UC-00004-1"},      {"hand-model", "UC-00005-1"},
                                                 {"learn-language", "UC-00006-1"}, {"edit-design", "UC-00007-1"}};
  const auto declared = [&](const std::string& name) {
    std::set<std::string> out;
    for (const auto& member : design.index().members(uc.at(name))) {
      const drift::ds::model::Entity* e = design.find(member);
      if (e && e->kind == drift::ds::model::Kind::Outcome) out.insert(e->name);
    }
    return out;
  };
  const drift::ds::model::Model small = load("small", drift::ds::api::Output::Model);
  const drift::ds::model::Model clean = load("kinds", drift::ds::api::Output::Findings);  // it checks clean; small has an error
  const drift::ds::model::Model broken = load("small", drift::ds::api::Output::Findings);
  const std::vector<std::pair<std::string, drift::ds::service::Outcome>> ended = {
      {"check-design", outcome("check-design", clean, {})},
      {"check-design", outcome("check-design", broken, {})},
      {"see-design", outcome("see-design", small, {{{"format", "layout"}, {"diagram", "CL_Small"}}})},
      {"see-design", outcome("see-design", small, {{{"format", "layout"}, {"diagram", "nope"}}})},
      {"ask-model", outcome("ask-model", small, {{{"question", "diagrams"}}})},
      {"ask-model", outcome("ask-model", small, {{{"question", "weather"}}})},
      {"hand-model", outcome("hand-model", small, {})},
      {"learn-language", outcome("learn-language", small, {})},
      {"learn-language", outcome("learn-language", small, {{{"topic", "nope"}}})},
      {"edit-design", outcome("edit-design", small, {{{"text", "package p {\n}\n"}, {"line", "1"}, {"column", "0"}}})},
  };
  std::set<std::string> seen;
  for (const auto& [name, end] : ended) {
    EXPECT_TRUE(declared(name).count(end.name)) << name << " ended in " << end.name << ", which " << uc.at(name) << " does not declare";
    // an end that is not the default says what happened, which its door words (DS-409)
    if (end.name != "default") EXPECT_FALSE(end.message.empty()) << name << " ended in " << end.name << " and says nothing";
    seen.insert(name + ":" + end.name);
  }
  // each end the use case can reach of itself is reached here
  for (const std::string reached :
       {"check-design:default", "check-design:errors", "see-design:no-diagram", "ask-model:unknown-question", "learn-language:no-topic"})
    EXPECT_TRUE(seen.count(reached)) << reached;
}

/// The playground's table receives its rows ordered (DS-270, REQ-01550-1): each after the one it sits under and one deeper,
/// the tops use cases first, then requirements, then constraints, each once.
// @verifies VER-01550-1
TEST_F(TestUseCases, PlayDesignListsTheRequirementsInTheReportsOrderEachWithItsDepth) {
  const std::map<std::string, int> rank{{"usecase", 0}, {"requirement", 1}, {"constraint", 2}};
  std::size_t listed = 0, nested = 0;
  for (const std::string ws : {"design", "kinds", "small"}) {
    const auto rows =
        nlohmann::json::parse(described("play-design", load(ws, drift::ds::api::Output::Model), Request{{}}, false))["artefacts"];
    std::map<std::string, int> depth;
    int lastTop = -1;
    for (const auto& r : rows) {
      const std::string id = r["id"], kind = r["kind"], parent = r["parent"];
      EXPECT_FALSE(depth.count(id)) << ws << " " << id;
      if (r["depth"] == 0) {
        const int at = rank.count(kind) ? rank.at(kind) : 3;
        EXPECT_GE(at, lastTop) << ws << " " << id;
        lastTop = at;
      } else {
        ASSERT_TRUE(depth.count(parent)) << ws << " " << id;
        EXPECT_EQ(r["depth"].get<int>(), depth.at(parent) + 1) << ws << " " << id;
        ++nested;
      }
      depth[id] = r["depth"].get<int>();
      ++listed;
    }
  }
  EXPECT_GT(listed, 40u);
  EXPECT_GT(nested, 10u);  // trees, not a flat list
}

TEST_F(TestUseCases, TheFactoryNamesEveryUseCaseAndAnyOtherNameIsNotImplemented) {
  const auto names = drift::ds::service::UseCaseFactory::names();
  EXPECT_EQ(names.size(), 7u);  // play-design, the playground's, since DS-460
  for (const auto& name : names) EXPECT_EQ(drift::ds::service::UseCaseFactory(metamodel).of(name)->name(), name);
  EXPECT_THROW(drift::ds::service::UseCaseFactory(metamodel).of("teleport"), drift::core::emit::NotImplemented);
}

TEST_F(TestUseCases, ARequestThatIsNotTheUseCasesIsABadRequestAndADrawingTakesOnlyWhatItReads) {
  const drift::ds::model::Model small = load("small", drift::ds::api::Output::Drawing, "CL_Small");
  EXPECT_THROW(outcome("ask-model", small, {}), drift::ds::service::BadRequest);  // a question is needed
  EXPECT_THROW(outcome("edit-design", small, {{{"text", ""}, {"line", "one"}, {"column", "0"}}}), drift::ds::service::BadRequest);
  EXPECT_THROW(outcome("see-design", small, {{{"format", "svg"}, {"diagram", "CL_Small"}}}),
               drift::core::emit::NotImplemented);  // no JSON (DS-474)
  // what each reads of a model: the viewer all a check derives, a drawing its three steps, the manual nothing
  const auto see = drift::ds::service::UseCaseFactory(metamodel).of("see-design");
  EXPECT_TRUE(same(see->needs(small, {{{"format", "layout"}, {"diagram", "CL_Small"}}}),
                   drift::ds::api::Api::stepsFor(drift::ds::api::Output::Drawing, small, "CL_Small")));
  EXPECT_TRUE(same(see->needs(small, {{{"format", "json"}}}), drift::ds::check::Selection::every()));
  EXPECT_TRUE(
      same(drift::ds::service::UseCaseFactory(metamodel).of("learn-language")->needs(small, {}), drift::ds::check::Selection::of({})));
}

// A workspace made for the answers of one question checks what that question reads, as ask-model chooses (DS-932):
// ds query entities checks the steps a drawing asks for, ds query findings every step; made for answers with no
// question named, every step, as before.
// @verifies VER-00899-1
TEST_F(TestUseCases, AWorkspaceMadeForOneQuestionChecksOnlyWhatThatQuestionReads) {
  using drift::ds::api::Api;
  using drift::ds::api::Output;
  const drift::ds::model::Model small = load("small", Output::Drawing, "CL_Small");
  const auto ask = drift::ds::service::UseCaseFactory(metamodel).of("ask-model");
  for (const std::string question : {"entities", "diagrams", "relations", "findings", "coverage"}) {
    EXPECT_TRUE(same(Api::stepsFor(Output::Answers, small, "", question), ask->needs(small, {{{"question", question}}}))) << question;
  }
  EXPECT_FALSE(Api::stepsFor(Output::Answers, small, "", "entities").has(drift::ds::check::Step::Rules));
  EXPECT_TRUE(Api::stepsFor(Output::Answers, small, "", "findings").has(drift::ds::check::Step::Rules));
  EXPECT_TRUE(same(Api::stepsFor(Output::Answers, small, ""), drift::ds::check::Selection::every()));
}

/// see-design draws every diagram (DS-474): each golden workspace's drawings in svg and text, as the text sink the
/// command line lends writes them, and its IR, as the JSON sink indented for a reader writes it, are what ds render wrote.
// @verifies VER-00322-1
TEST_F(TestUseCases, SeeDesignDrawsEveryDiagramAsDsRenderWroteIt) {
  std::size_t compared = 0;
  for (const std::string ws : {"design", "kinds", "small"}) {
    for (const auto& entry : fs::directory_iterator(kGolden + "/expected/" + ws + "/diagrams")) {
      const std::string name = entry.path().filename().string();
      const auto ends = [&name](const std::string& suffix) {
        return name.size() > suffix.size() && name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
      };
      std::string format, diagram;
      if (ends(".svg")) format = "svg", diagram = name.substr(0, name.size() - 4);
      if (ends(".txt") && !ends(".cells.txt")) format = "text", diagram = name.substr(0, name.size() - 4);
      if (ends(".ir.json")) format = "ir", diagram = name.substr(0, name.size() - 8);
      if (format.empty()) continue;
      // asked as the command line asks: whole, naming the workspace, in a terminal that shows no colour
      const Request request{
          {{"format", format}, {"diagram", diagram}, {"width", "0"}, {"color", "false"}, {"workspace", ws}, {"whole", "true"}}};
      const drift::ds::model::Model model = load(ws, drift::ds::api::Output::Drawing, diagram);
      const std::string got = format == "ir" ? described("see-design", model, request, true) : seen(model, request);
      EXPECT_EQ(got, read(entry.path())) << ws << " " << name;
      ++compared;
    }
  }
  EXPECT_GT(compared, 100u);  // every drawing and every IR of the three workspaces
}

/// The viewer's page is see-design's (DS-474): what ds render writes of each golden workspace, and framed on a diagram,
/// what it shows is where it opens; a diagram the workspace lacks is no-diagram.
// @verifies VER-00322-1
TEST_F(TestUseCases, SeeDesignWritesTheViewersPageFramedOnADiagram) {
  for (const std::string ws : {"design", "kinds", "small"}) {
    const drift::ds::model::Model model = load(ws, drift::ds::api::Output::Viewer);
    // titled after the workspace, as the command line titles it
    const std::string page = seen(model, {{{"format", "html"}, {"title", ws}, {"embed", "false"}, {"height", "640"}}});
    // a golden page over 256 KiB is kept as its sha256 and size (test_golden.py's WHOLE, DS-1162)
    const std::string pinned = kGolden + "/expected/" + ws + "/scene.html.sha256";
    if (std::filesystem::exists(pinned))
      EXPECT_EQ(sha256Line(page), read(pinned)) << ws;
    else
      EXPECT_EQ(page, read(kGolden + "/expected/" + ws + "/scene.html")) << ws;
  }
  const drift::ds::model::Model kinds = load("kinds", drift::ds::api::Output::Viewer);
  const std::string framed = seen(kinds, {{{"format", "html"}, {"title", "kinds"}, {"diagram", "CL_Hola"}}});
  EXPECT_NE(framed.find("hola@core::Greeter"), std::string::npos);  // in the focus, which travels outside the pack
  EXPECT_EQ(outcome("see-design", kinds, {{{"format", "html"}, {"diagram", "CL_Nope"}}}).name, "no-diagram");
}

/// Asked whole, as the command line asks (DS-433): a diagram that reads a file that did not read whole is said, finding
/// by finding, and not drawn; one that is missing while files do not read whole names them all. Not asked whole, as an
/// editor asks, it draws what it can.
// @verifies VER-00322-1
TEST_F(TestUseCases, SeeDesignAskedWholeSaysADiagramThatDidNotReadWhole) {
  drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
  const std::vector<drift::core::parse::ParsedFile> files = {
      parser.parseText("broken/a.ds",
                       "package p {\n  module m {\n    class A {\n    }\n  }\n}\ndiagram CL_A {\n  kind: class\n  include: p@m::*\n}\n"),
      parser.parseText("broken/b.ds", "package p {\n  module m {\n    class B {\n"),
      parser.parseText("broken/c.ds", "package q {\n  class C {\n"),
      parser.parseText("broken/d.ds", "diagram CL_D {\n  kind: class\n  include: p@m::*\n}\npackage z {\n  class Y {\n")};
  const drift::ds::model::Model model = drift::ds::api::Api(metamodel).load(files, drift::ds::api::Output::Drawing, "CL_A");
  const Request whole{{{"format", "text"}, {"workspace", "broken"}, {"whole", "true"}}};
  const auto asked = [&whole](const std::string& diagram) {
    Request r = whole;
    r.arguments["diagram"] = diagram;
    return r;
  };
  // how it ended, lent the text sink a drawing in text goes into
  const auto ended = [this, &model](const Request& request) {
    const auto sink = drift::core::emit::SinkFactory::text();
    return drift::ds::service::UseCaseFactory(metamodel).of("see-design")->run(model, request, *sink);
  };
  // a broken file it does not read stops nothing
  EXPECT_EQ(ended(asked("CL_A")).name, "default");
  EXPECT_FALSE(seen(model, asked("CL_A")).empty());
  // its own file does not parse: that finding, then why
  const drift::ds::service::Outcome own = ended(asked("CL_D"));
  EXPECT_EQ(own.name, "no-diagram");
  EXPECT_EQ(own.message,
            "broken/d.ds:5:1  E-SYNTAX  the file does not parse: unexpected `package z {` at the top of the file; it takes diagram, "
            "package, style, +, -, #\n"  // a package may be marked
            "CL_D is not drawn: a file it reads does not read whole");
  // missing, while files do not read whole: each of them, as ds check says it, then what may be why
  const drift::ds::service::Outcome gone = ended(asked("CL_Gone"));
  EXPECT_EQ(gone.name, "no-diagram");
  EXPECT_EQ(gone.message.rfind("broken/b.ds:1:1  E-SYNTAX  the file does not parse", 0), 0u);
  EXPECT_NE(gone.message.find("\nbroken/c.ds:1:1  E-SYNTAX"), std::string::npos);
  const std::string tail = "CL_Gone is not found, and 3 files of broken do not read whole: what did not parse may be why";
  EXPECT_EQ(gone.message.substr(gone.message.size() - tail.size()), tail);
  // not asked whole: drawn of what there is, and a missing one is only missing
  EXPECT_EQ(ended({{{"format", "text"}, {"diagram", "CL_D"}}}).name, "default");
  const drift::ds::service::Outcome missing = ended({{{"format", "svg"}, {"diagram", "CL_Gone"}}});
  EXPECT_EQ(missing.name, "no-diagram");
  EXPECT_EQ(missing.message, "no diagram named CL_Gone");
}

}  // namespace

namespace {

/// REQ-00851-1 (DS-907): a query that finds nothing says why in a line, beside an empty answer and exit 0; one that
/// finds something says nothing more.
// @verifies VER-00851-1
TEST_F(TestUseCases, AQueryThatFindsNothingSaysWhyInALine) {
  const drift::ds::model::Model clean = load("kinds", drift::ds::api::Output::Findings);  // it checks clean
  const drift::ds::service::Outcome none = outcome("ask-model", clean, {{{"question", "findings"}}});
  EXPECT_EQ(none.name, "default");
  EXPECT_EQ(none.message, "ds query: no finding");
  EXPECT_EQ(described("ask-model", clean, {{{"question", "findings"}}}, false), "[]\n");
  const drift::ds::model::Model small = load("small", drift::ds::api::Output::Model);
  const drift::ds::service::Outcome some = outcome("ask-model", small, {{{"question", "diagrams"}}});
  EXPECT_EQ(some.name, "default");
  EXPECT_EQ(some.message, "");
}

/// Each question the query asks has its own sentence for an empty answer, not the one a question nobody named gets.
// @verifies VER-00851-1
TEST_F(TestUseCases, EveryQuestionSaysItsOwnEmptyAnswer) {
  for (const auto& q : drift::ds::query::Query::questions())
    EXPECT_NE(drift::ds::query::Query::whyEmpty(q.name, "x").rfind("nothing answers ", 0), 0u) << q.name;
}

}  // namespace
