// The viewer page as the command line writes it (DS-483): `ds render <ws> -f html` on a workspace with a walkthrough
// carries its cards and its mode, and is the page the engine's door writes; a drawing alone goes the same one path.
// ds is run from outside, as a user runs it; the engine is linked only to read the page and to say what it should be.
// @verifies SVER-00035-1
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

#include "drift/core/format/Format.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// What ds writes on stdout, through the system's own shell, sh or cmd (DS-915).
std::string ds(const std::string& args) {
#ifdef _WIN32
  const std::string command = std::string(DRIFTSPEC_DS_BIN) + " " + args + " 2>NUL";
  FILE* p = ::_popen(command.c_str(), "rb");
#else
  const std::string command = std::string(DRIFTSPEC_DS_BIN) + " " + args + " 2>/dev/null";
  FILE* p = ::popen(command.c_str(), "r");
#endif
  std::string out;
  if (p) {
    char buffer[4096];
    size_t n;
    while ((n = fread(buffer, 1, sizeof buffer, p)) > 0) out.append(buffer, n);
#ifdef _WIN32
    ::_pclose(p);
#else
    ::pclose(p);
#endif
  }
  return out;
}

/// What a page packs under a name, inflated; "" when it packs nothing so named.
std::string packed(const std::string& page, const std::string& name) {
  const std::string mark = "const " + name + "='";
  const size_t from = page.find(mark);
  if (from == std::string::npos) return "";
  const size_t start = from + mark.size(), end = page.find('\'', start);
  return drift::core::format::common::Packing::unpack(page.substr(start, end - start));
}

/// The .ds files of a workspace, read as the engine's door is given them.
drift::ds::api::Files filesOf(const std::string& dir) {
  drift::ds::api::Files out;
  for (const auto& e : std::filesystem::recursive_directory_iterator(dir)) {
    if (!e.is_regular_file() || e.path().extension() != ".ds") continue;
    std::ifstream in(e.path(), std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    out[e.path().generic_string()] = text.str();  // named as ds names them, with '/' on Windows too (DS-917)
  }
  return out;
}

const std::string kShop = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/shop";

TEST(TestWalkthroughCli, TheCommandLinesViewerPageCarriesTheCardsAndIsTheDoorsPage) {
  const std::string page = ds("render " + kShop + " -f html");
  ASSERT_NE(page.find("const DRAWINGS='"), std::string::npos) << "the page carries no cards";
  EXPECT_NE(packed(page, "VIEWER").find("function walkDecode("), std::string::npos) << "nor the mode that plays them";
  const drift::ds::model::Metamodel metamodel;
  const auto ws = drift::ds::api::Workspace::madeFor(metamodel, filesOf(kShop), drift::ds::api::Output::Viewer, "", 1,
                                                     kShop);                     // the same folder (REQ-00763-1)
  EXPECT_EQ(packed(page, "DRAWINGS"), packed(ws.page("shop", {}), "DRAWINGS"));  // the same cards as the door's page
}

TEST(TestWalkthroughCli, ADiagramDrawnAloneIsItsCardByteForByte) {
  const std::string page = ds("render " + kShop + " -f html");
  const auto cards = nlohmann::json::parse(packed(page, "DRAWINGS"));
  for (const char* d : {"CL_Shop", "SEQ_Buy", "REQ_Shop"}) {
    ASSERT_TRUE(cards.contains(d)) << d << " has no card";
    EXPECT_EQ(cards.at(d).get<std::string>(), ds("render " + kShop + " " + d + " -f svg"))
        << d << "'s card is not what render -f svg draws";
  }
}

}  // namespace
