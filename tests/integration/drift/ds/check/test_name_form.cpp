#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/model/NameForm.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace {

using drift::ds::model::ArtefactName;
using drift::ds::model::Identity;
using drift::ds::model::NameForm;

/// A reference's name read once (DS-734, REQ-00382-1): over every reference the binder notes in DriftSpec's design, the
/// examples and the corpora, the form agrees with the scans it replaces.
class TestNameForm : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  static std::vector<std::string> workspaces() {
    std::vector<std::string> out{std::string(DRIFTSPEC_SOURCE_DIR) + "/design"};
    for (const char* root : {DRIFTSPEC_EXAMPLES_DIR, DRIFTSPEC_CORPUS_DIR})
      for (const auto& d : std::filesystem::directory_iterator(root))
        if (d.is_directory()) out.push_back(d.path().string());
    return out;
  }
};

// @verifies VER-00442-1
TEST_F(TestNameForm, EveryReferenceReadsAsTheScansReadIt) {
  int read = 0;
  for (const auto& dir : workspaces()) {
    drift::ds::model::Model model{metamodel};
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(dir)) binder.bind(f);
    for (const auto& r : binder.notes().references) {
      const std::string& name = r.target;
      const NameForm form = NameForm::of(name);
      EXPECT_EQ(form.qualified, Identity(name).isQualified()) << dir << " " << name;
      EXPECT_EQ(form.absolute, Identity(name).isAbsolute()) << dir << " " << name;
      EXPECT_EQ(form.artefact, ArtefactName::matches(name)) << dir << " " << name;
      EXPECT_EQ(name.substr(0, form.stem), ArtefactName(name).withoutRevision().text()) << dir << " " << name;
      ++read;
    }
  }
  EXPECT_GT(read, 1000);
}

}  // namespace
