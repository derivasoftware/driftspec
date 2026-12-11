#ifndef DRIFTSPEC_TESTS_SUPPORT_DESIGNRULES_HPP
#define DRIFTSPEC_TESTS_SUPPORT_DESIGNRULES_HPP

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"

namespace drift {
namespace ds {
namespace test {

/// The rules of ds's own design, checked with deliberate violations written into it (DS-365; DS-872): what every
/// "Principles" test asks. The design is read from disk once per test program; each check binds the whole design
/// again, with its edits, and runs the rule check and the steps it needs, not every step.
class DesignRules {
 public:
  /// A line to write into one file of ds's design, after the line that starts with `after`.
  struct Edit {
    std::string file;   ///< the file's path under design/, as ds/bind.ds; driftcore:ds/emit.ds is one of driftcore's (DS-949)
    std::string after;  ///< the start of the line it goes after; it must occur once
    std::string line;   ///< what is written, ending in a newline
  };

  /// The rules of ds's design that the design with these edits breaks: the rule's identity, once per finding.
  /// `steps` is what the check runs; the rule check alone finds what every step finds (DS-872).
  static std::vector<std::string> broken(const std::vector<Edit>& edits, const drift::ds::check::Selection& steps = rulesOnly()) {
    const drift::ds::model::Metamodel metamodel;
    std::vector<drift::core::parse::ParsedFile> files;
    // ds's design, then driftcore's beside it, two specs (DS-975): the rules ds's design writes about driftcore are
    // decided by driftcore's own design, and since driftspec's copies of it went (DS-949) an edit reaches it there
    std::vector<int> applied(edits.size(), 0);
    edited(design(), "", edits, applied, files);
    edited(beside(), "driftcore:", edits, applied, files);
    for (std::size_t i = 0; i < edits.size(); ++i)  // an edit whose file is in neither spec is said, not skipped
      EXPECT_EQ(applied[i], 1) << edits[i].file << " is no file of the design: " << edits[i].after;
    const drift::ds::api::Api api(metamodel);
    const drift::ds::model::Model model =
        api.checked(api.bound(files, {std::string(DRIFTSPEC_SOURCE_DIR) + "/design", std::string(DRIFTCORE_DESIGN_DIR)}), steps);
    std::vector<std::string> out;
    for (const auto& f : model.findings())
      if (f.code == "E-RULE-BROKEN") out.push_back(f.message.substr(0, f.message.find(' ')));
    return out;
  }

  static bool has(const std::vector<std::string>& rules, const std::string& rule) {
    for (const auto& r : rules)
      if (r == rule) return true;
    return false;
  }

  /// The rule check, and the steps it needs.
  static drift::ds::check::Selection rulesOnly() { return drift::ds::check::Selection::of({drift::ds::check::Step::Rules}); }

 private:
  /// `from` with the edits that name one of its files, `spec` before the path, appended to `out`; `applied` counts
  /// each edit's uses.
  static void edited(const std::vector<drift::core::parse::ParsedFile>& from, const std::string& spec, const std::vector<Edit>& edits,
                     std::vector<int>& applied, std::vector<drift::core::parse::ParsedFile>& out) {
    for (auto file : from) {
      for (std::size_t i = 0; i < edits.size(); ++i) {
        const Edit& edit = edits[i];
        if (edit.file.compare(0, spec.size(), spec) != 0 || (spec.empty() && edit.file.find(':') != std::string::npos)) continue;
        const std::string suffix = "/design/" + edit.file.substr(spec.size());
        std::string path = file.path;  // driftcore names a file as the system writes paths: '\\' on Windows (DS-915)
        std::replace(path.begin(), path.end(), '\\', '/');
        if (path.size() < suffix.size() || path.compare(path.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
        const std::size_t at = file.text.find("\n" + edit.after);
        EXPECT_NE(at, std::string::npos) << edit.after;
        EXPECT_EQ(file.text.find("\n" + edit.after, at + 1), std::string::npos) << edit.after << " occurs twice";
        const std::size_t end = file.text.find('\n', at + 1) + 1;
        ++applied[i];
        file = parser().parseText(file.path, file.text.substr(0, end) + edit.line + file.text.substr(end));
      }
      out.push_back(std::move(file));
    }
  }
  static drift::core::parse::Parser& parser() {
    static drift::core::parse::Parser p{drift::ds::parse::DriftSpecLanguage::language()};
    return p;
  }
  /// ds's design as it is on disk, read once: about 30 ms of each check before (DS-872).
  static const std::vector<drift::core::parse::ParsedFile>& design() {
    static const auto files = parser().parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/design");
    return files;
  }
  /// driftcore's design, the one this build fetched, read once (DS-975).
  static const std::vector<drift::core::parse::ParsedFile>& beside() {
    static const auto files = parser().parseDirectory(std::string(DRIFTCORE_DESIGN_DIR));
    return files;
  }
};

}  // namespace test
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_TESTS_SUPPORT_DESIGNRULES_HPP
