// @verifies VER-00255-2
#include <gtest/gtest.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/bind/Fragments.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using Files = std::map<std::string, std::string>;

/// A workspace's files bound version after version with the fragments the one before left (DS-1255, REQ-00107-2):
/// each version's model, checked, is the one its files bound in one pass make; a file whose text is unchanged is
/// written again from its fragment only while what it read of the other files reads the same.
class TestBoundAgain : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::bind::Fragments fragments;

  std::map<std::string, drift::core::parse::ParsedFile> kept;  ///< as a workspace keeps them: parsed again only when changed

  std::vector<drift::core::parse::ParsedFile> parsed(const Files& files) {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    std::map<std::string, drift::core::parse::ParsedFile> now;
    for (const auto& [path, text] : files) {
      const auto held = kept.find(path);
      now[path] = held != kept.end() && held->second.text == text ? held->second : parser.parseText(path, text);
    }
    kept = now;
    std::vector<drift::core::parse::ParsedFile> out;
    for (const auto& p : now) out.push_back(p.second);
    return out;
  }

  /// The checked model as JSON, and its findings: what a reader of the model reads of it.
  std::string written(drift::ds::api::Bound bound) const {
    const drift::ds::api::Api api(metamodel);
    const drift::ds::model::Model model = api.checked(std::move(bound), drift::ds::check::Selection::every());
    const auto sink = drift::core::emit::SinkFactory::json(false);
    drift::ds::exporter::JsonExport(metamodel).render(model, *sink);
    std::string findings;
    for (const auto& f : model.findings())
      findings += f.code + " " + f.location.file + ":" + std::to_string(f.location.line) + " " + f.message + "\n";
    return sink->result() + "\n" + findings;
  }

  /// This version bound with the fragments, and its model the one-pass model.
  void boundAgain(const Files& files) {
    const drift::ds::api::Api api(metamodel);
    const std::vector<drift::core::parse::ParsedFile> read = parsed(files);
    EXPECT_EQ(written(api.bound(read, {}, fragments)), written(api.bound(read, {})));
  }
};

/// A file whose text is unchanged, beside one that changes, is written again from its fragment.
TEST_F(TestBoundAgain, AFileReadTheSameIsWrittenAgainFromItsFragment) {
  const std::string kept = "package shop {\n  class Till {\n    + open() -> int\n  }\n}\n";
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n    - lines: int\n  }\n}\n"}, {"b.ds", kept}});
  EXPECT_EQ(fragments.bound(), 2u);
  EXPECT_EQ(fragments.replayed(), 0u);
  boundAgain({{"a.ds", "package shop {\n  class Basket {\n    - lines: int\n  }\n}\n"}, {"b.ds", kept}});
  EXPECT_EQ(fragments.bound(), 1u);
  EXPECT_EQ(fragments.replayed(), 1u);
}

/// A module the file reopens adds no containment (DS-48): when the file before stops declaring it, the unchanged
/// file declares it first and adds it, so its fragment, which found it declared, is bound again.
TEST_F(TestBoundAgain, AFileThatFoundWhatAnotherFileNoLongerDeclaresIsBoundAgain) {
  const std::string reopens = "package shop {\n  module store {\n    class Till {\n    }\n  }\n}\n";
  boundAgain({{"a.ds", "package shop {\n  module store {\n    class Cart {\n    }\n  }\n}\n"}, {"b.ds", reopens}});
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\n"}, {"b.ds", reopens}});
  EXPECT_EQ(fragments.bound(), 2u) << "b.ds found shop@store declared by a.ds, and a.ds declares it no more";
  EXPECT_EQ(fragments.replayed(), 0u);
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\n"}, {"b.ds", reopens}});
  EXPECT_EQ(fragments.replayed(), 2u);
}

/// A package declared in two files adds its fields up (DS-989): the unchanged file adds to what the changed one says.
TEST_F(TestBoundAgain, APackageDeclaredInTwoFilesAddsUpWhicheverChanges) {
  const std::string second = "package shop {\n  language: python\n  class Till {\n  }\n}\n";
  boundAgain({{"a.ds", "package shop {\n  language: cpp\n}\n"}, {"b.ds", second}});
  boundAgain({{"a.ds", "package shop {\n  language: go\n}\n"}, {"b.ds", second}});
  EXPECT_EQ(fragments.bound(), 2u) << "b.ds found shop as a.ds said it";
  boundAgain({{"a.ds", "package shop {\n  language: go\n}\n"}, {"b.ds", second}});
  EXPECT_EQ(fragments.replayed(), 2u);
}

/// The top packages name every artefact's spec (REQ-00906-1): a file that writes another lets every fragment go.
TEST_F(TestBoundAgain, AnotherTopPackageBindsEveryFileAgain) {
  const std::string kept = "package shop {\n  requirement REQ-00001-1 {\n    title: The till shall open\n  }\n}\n";
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\n"}, {"b.ds", kept}});
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\npackage home {\n}\n"}, {"b.ds", kept}});
  EXPECT_EQ(fragments.bound(), 2u);
  EXPECT_EQ(fragments.replayed(), 0u);
}

/// A file no longer read leaves no fragment, and one read again is bound.
TEST_F(TestBoundAgain, AFileNoLongerReadLeavesNoFragment) {
  const std::string b = "package shop {\n  class Till {\n  }\n}\n";
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\n"}, {"b.ds", b}});
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\n"}});
  EXPECT_EQ(fragments.replayed(), 1u);
  boundAgain({{"a.ds", "package shop {\n  class Cart {\n  }\n}\n"}, {"b.ds", b}});
  EXPECT_EQ(fragments.replayed(), 1u);
  EXPECT_EQ(fragments.bound(), 1u);
}

}  // namespace
