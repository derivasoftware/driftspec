// @verifies VER-01772-1
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <vector>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

using nlohmann::json;

/// Where each field is written (REQ-01772-2), held to the file itself: the bytes at a place are what the file writes.
class TestFieldPlaces : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  static drift::ds::api::Workspace loaded(const drift::ds::model::Metamodel& metamodel, const drift::ds::api::Files& files) {
    return drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Model);
  }

  /// The bytes of `text` from the location's start to its end: lines and columns from one, columns in bytes.
  static std::string at(const std::string& text, const json& location) {
    const auto offset = [&](const json& place) {
      std::size_t start = 0;
      for (int line = 1; line < place["line"].get<int>(); ++line) start = text.find('\n', start) + 1;
      return start + place["column"].get<std::size_t>() - 1;
    };
    const std::size_t from = offset(location);
    return text.substr(from, offset(location["end"]) - from);
  }

  /// Each field of an entity as the file writes it: "key|the whole|its value".
  static std::vector<std::string> read(const drift::ds::api::Workspace& workspace, const std::string& id,
                                       const drift::ds::api::Files& files) {
    std::vector<std::string> out;
    for (const auto& w : json::parse(workspace.places(id))) {
      const std::string& text = files.at(w["location"]["file"].get<std::string>());
      out.push_back(w["key"].get<std::string>() + "|" + at(text, w["location"]) + "|" + at(text, w["value"]));
    }
    return out;
  }

  using Read = std::vector<std::string>;
};

TEST_F(TestFieldPlaces, TheTextAtEachPlaceIsTheFieldAndTheValueWritten) {
  const drift::ds::api::Files files{{"a.ds",
                                     "package p {\n"
                                     "  constraint CST-00001-1 {  // a note\n"
                                     "    title:   Boils   // said twice\n"
                                     "    status: draft\n"
                                     "    bok:\n"
                                     "      BOK-00001-1\n"
                                     "      BOK-00002-1\n"
                                     "    // after the list\n"
                                     "    method: test\n"
                                     "  }\n"
                                     "  requirement REQ-00001-1: The kettle shall boil\n"
                                     "}\n"}};
  const auto workspace = loaded(metamodel, files);
  EXPECT_EQ(read(workspace, "CST-00001-1", files),
            (Read{"title|title:   Boils|Boils", "status|status: draft|draft",
                  "bok|bok:\n      BOK-00001-1\n      BOK-00002-1|BOK-00001-1\n      BOK-00002-1", "method|method: test|test"}));
  EXPECT_EQ(workspace.places("REQ-00001-1"), "[]");  // the one-line form writes no key
}

TEST_F(TestFieldPlaces, AKeyWrittenTwiceIsTwoPlacesAndAnEmptyValueIsRightAfterItsColon) {
  const drift::ds::api::Files files{{"a.ds",
                                     "package p {\n"
                                     "  constraint CST-00001-1 {\n"
                                     "    bok: BOK-00001-1, BOK-00002-1\n"
                                     "    bok: BOK-00003-1\n"
                                     "  }\n"
                                     "  verification VER-00002-1 { title: }\n"
                                     "}\n"}};
  const auto workspace = loaded(metamodel, files);
  EXPECT_EQ(read(workspace, "VER-00002-1", files), (Read{"title|title:|"}));
  EXPECT_EQ(read(workspace, "CST-00001-1", files),
            (Read{"bok|bok: BOK-00001-1, BOK-00002-1|BOK-00001-1, BOK-00002-1", "bok|bok: BOK-00003-1|BOK-00003-1"}));
}

TEST_F(TestFieldPlaces, AFileOfCrlfAndOfLettersOfMoreThanAByteIsCountedInItsOwnBytes) {
  const drift::ds::api::Files files{{"a.ds",
                                     "package p {\r\n"
                                     "  constraint CST-00001-1 { title: Ñandú rápido\r\n"
                                     "    status: draft\r\n"
                                     "    text:\r\n"
                                     "      uno\r\n"
                                     "      añadido\r\n"
                                     "  }\r\n"
                                     "}\r\n"}};
  EXPECT_EQ(read(loaded(metamodel, files), "CST-00001-1", files),
            (Read{"title|title: Ñandú rápido|Ñandú rápido", "status|status: draft|draft",
                  "text|text:\r\n      uno\r\n      añadido|uno\r\n      añadido"}));
}

TEST_F(TestFieldPlaces, AMemberSaysWhereItsFieldsAreAndABoxReopenedThoseOfEachFile) {
  const drift::ds::api::Files files{
      {"a.ds",
       "package p {\n  module m {\n    note: first\n    class C {\n      + go() -> none {\n        note: runs\n      }\n    }\n  }\n}\n"},
      {"b.ds", "package p {\n  module m {\n    note: second\n  }\n}\n"}};
  const auto workspace = loaded(metamodel, files);
  EXPECT_EQ(read(workspace, "p@m", files), (Read{"note|note: first|first", "note|note: second|second"}));
  EXPECT_EQ(read(workspace, "p@m::C::go", files), (Read{"note|note: runs|runs"}));
}

TEST_F(TestFieldPlaces, AReloadThatBindsNothingAgainKeepsThem) {
  const drift::ds::api::Files files{
      {"a.ds",
       "package p {\n  module m {\n    note: first\n    class C {\n      + go() -> none {\n        note: runs\n      }\n    }\n  }\n}\n"},
      {"b.ds", "package p {\n  module m {\n    note: second\n  }\n}\n"}};
  auto workspace = drift::ds::api::Workspace::madeFor(metamodel, files, drift::ds::api::Output::Model);
  const std::string before = workspace.places("p@m");
  workspace.reload(files, true);
  EXPECT_EQ(workspace.places("p@m"), before);
  EXPECT_EQ(read(workspace, "p@m", files), (Read{"note|note: first|first", "note|note: second|second"}));
}

TEST_F(TestFieldPlaces, TheExportCarriesNone) {
  const drift::ds::api::Files files{{"a.ds", "package p {\n  constraint CST-00001-1 {\n    title: Boils\n  }\n}\n"}};
  const auto workspace = loaded(metamodel, files);
  EXPECT_EQ(workspace.places("nobody"), "[]");
  const json found = json::parse(workspace.find("CST-00001-1"));
  std::vector<std::string> said;
  for (const auto& [key, value] : found.items()) said.push_back(key);
  EXPECT_EQ(said, (std::vector<std::string>{"expected", "fields", "flags", "id", "kind", "location", "name", "scope"}));
  const json model = json::parse(workspace.exportModel());
  for (const auto& e : model["entities"])
    if (e["id"] == "CST-00001-1") EXPECT_EQ(e, found);
}

}  // namespace
