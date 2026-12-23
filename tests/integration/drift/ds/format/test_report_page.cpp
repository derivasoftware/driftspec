// @verifies VER-00971-1
#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/ds/format/FormatFactory.hpp"

namespace {

/// The report (REQ-00971-1): every requirement once in its tree, each with what realises, verifies and shows it, then
/// every diagram drawn, each with the requirements it shows, in the look it is handed. Written from a scene made here.
class TestReportPage : public ::testing::Test {
 protected:
  drift::core::scene::SceneDocument document;
  drift::core::format::FormatOptions options;

  void SetUp() override {
    drift::core::scene::Node box, row;
    box.id = "p@m::C";
    box.kind = "unit";
    row.id = "p@m::C::run";
    row.kind = "row";
    row.parent = "p@m::C";
    document.nodes = {box, row};
    drift::core::scene::Requirement uc, top, child, orphan;
    uc.id = "UC-00001-1";
    uc.kind = "usecase";
    uc.title = "Run it";
    top.id = "SREQ-00001-1";
    top.kind = "requirement";
    top.title = "The system shall run";
    top.status = "approved";
    child.id = "REQ-00001-1";
    child.kind = "requirement";
    child.title = "C shall run <fast> & well";
    child.status = "draft";
    child.parent = "SREQ-00001-1";
    child.nodes = {"p@m::C::run"};  // a member: it counts for its box
    orphan.id = "REQ-00002-1";
    orphan.kind = "requirement";
    orphan.title = "It refines what the scene does not carry";
    orphan.parent = "REQ-09999-1";
    document.requirements = {child, orphan, top, uc};
    drift::core::scene::Verification v;
    v.id = "VER-00001-1";
    v.title = "Tests confirm C runs";
    v.method = "test";
    v.tests = {"tests/test_c.cpp::TestC.ItRuns"};
    v.requirements = {"REQ-00001-1"};
    document.verifications = {v};
    document.diagrams = {{"CL_C", "class", {"p@m::C"}}};
    options.title = "work<space>";
    options.css = ":root{--bg:#123456}";
    options.drawings = {{"CL_C", "<svg id=\"drawn-c\"></svg>"}, {"SEQ_Run", "<svg id=\"drawn-run\"></svg>"}};
  }

  std::string page() const {
    const auto sink = drift::core::emit::SinkFactory::json(false);
    return drift::ds::format::FormatFactory::scene().at("report")->write(document, options, *sink);
  }

  static std::size_t count(const std::string& text, const std::string& what) {
    std::size_t n = 0;
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size())) ++n;
    return n;
  }
};

// @verifies VER-00971-1
// @verifies VER-01550-1
TEST_F(TestReportPage, EveryRequirementIsWrittenOnceInItsTreeUseCasesFirstAndOneWhoseParentIsMissingAtTheTop) {
  const std::string h = page();
  for (const char* id : {"UC-00001-1", "SREQ-00001-1", "REQ-00001-1", "REQ-00002-1"})
    EXPECT_EQ(count(h, std::string("<article id=\"r-") + id + "\""), 1u) << id;
  EXPECT_LT(h.find("id=\"r-UC-00001-1\""), h.find("id=\"r-SREQ-00001-1\""));  // the use cases first
  const std::size_t top = h.find("id=\"r-SREQ-00001-1\""), child = h.find("id=\"r-REQ-00001-1\"");
  EXPECT_LT(top, child);
  EXPECT_NE(h.substr(top, child - top).find("class=\"children\""), std::string::npos);  // nested in what it refines
  EXPECT_EQ(count(h, "<article "), count(h, "</article>"));                             // each closed, its children inside (DS-270)
  EXPECT_EQ(count(h, "<div class=\"children\">"), count(h, "</div></article>"));
}

TEST_F(TestReportPage, ARequirementSaysWhatVerifiesItAndLinksTheDiagramsThatShowItAMemberCountingForItsBox) {
  const std::string h = page();
  const std::size_t at = h.find("id=\"r-REQ-00001-1\"");
  const std::string article = h.substr(at, h.find("</article>", at) - at);
  EXPECT_NE(article.find("VER-00001-1"), std::string::npos);
  EXPECT_NE(article.find("tests/test_c.cpp::TestC.ItRuns"), std::string::npos);
  EXPECT_NE(article.find("href=\"#d-CL_C\""), std::string::npos);
  const std::size_t fig = h.find("<figure id=\"d-CL_C\"");
  EXPECT_NE(h.substr(fig, h.find("</figure>", fig) - fig).find("href=\"#r-REQ-00001-1\""), std::string::npos);  // and back
}

TEST_F(TestReportPage, EveryDrawingIsAFigureOnceEvenOneTheSceneDoesNotList) {
  const std::string h = page();
  EXPECT_EQ(count(h, "<figure id=\"d-CL_C\""), 1u);
  EXPECT_EQ(count(h, "<figure id=\"d-SEQ_Run\""), 1u);
  EXPECT_EQ(count(h, "<svg id=\"drawn-c\">"), 1u);
  EXPECT_EQ(count(h, "<svg id=\"drawn-run\">"), 1u);
}

TEST_F(TestReportPage, EachDiagramHasItsOwnAnchorAndEachStylesheetOfTheDrawingsIsCarriedOnce) {
  document.diagrams.clear();
  const std::string style = "<style>.pr-diagram{fill:none}</style>";
  options.drawings = {{"A.B", "<svg id=\"one\">" + style + "</svg>"},
                      {"A/B", "<svg id=\"two\">" + style + "<style>.other{}</style></svg>"}};
  const std::string h = page();
  EXPECT_EQ(count(h, "<figure id=\"d-A.2eB\""), 1u);  // . and / would both have been .
  EXPECT_EQ(count(h, "<figure id=\"d-A.2fB\""), 1u);
  EXPECT_EQ(count(h, style), 1u);  // the page holds it once, for every drawing
  EXPECT_EQ(count(h, "<style>.other{}</style>"), 1u);
}

TEST_F(TestReportPage, ItIsOnePageInTheLookItIsHandedWithEveryTextEscaped) {
  const std::string h = page();
  EXPECT_EQ(h.rfind("<!doctype html>", 0), 0u);
  EXPECT_NE(h.find(":root{--bg:#123456}"), std::string::npos);
  EXPECT_LT(h.find("body{margin:0"), h.find(":root{--bg:#123456}"));  // its layout first, the look handed over it
  EXPECT_NE(h.find("<title>work&lt;space&gt;</title>"), std::string::npos);
  EXPECT_NE(h.find("C shall run &lt;fast&gt; &amp; well"), std::string::npos);
  EXPECT_EQ(h.find("<fast>"), std::string::npos);
}

}  // namespace
