#ifndef DRIFTSPEC_MODEL_SPECS_HPP
#define DRIFTSPEC_MODEL_SPECS_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

namespace drift {
namespace ds {
namespace model {

/// The specs a model was read from (REQ-00906-1): each workspace ds was given is one, named after the top package it
/// writes that no other one given writes, else after its folder. With one spec, nothing is qualified and every
/// identity is as written (REQ-00907-1).
class Specs {
 public:
  /// One spec, the files of nobody's folder: what an editor or a caller that names its files reads.
  Specs() = default;
  /// The specs of `folders`, the first the reader's own, from the top packages each file writes (`tops`, by path):
  /// a file is of the folder its path starts with, the longest when several do; a file of none is of the first.
  /// Two specs that come out with one name are refused (std::invalid_argument, naming both folders): spec:ID would
  /// mean either (REQ-00906-1).
  static Specs of(const std::vector<std::string>& folders, const std::map<std::string, std::vector<std::string>>& tops);

  /// Whether more than one spec was read: then an artefact is spec:ID.
  bool several() const { return names_.size() > 1; }
  /// The specs' names, in the order their folders were given.
  const std::vector<std::string>& names() const { return names_; }
  /// The folders they were read from, in the same order.
  const std::vector<std::string>& folders() const { return folders_; }
  /// The name of the spec a file is of; "" when one spec was read.
  std::string specOf(const std::string& file) const;
  /// The identity an artefact written `written` in `file` has (REQ-00907-1): ID or spec:ID as declared or as named
  /// from another spec; "" when it names a spec that was not read (REQ-00908-1), which relates nothing.
  std::string artefact(const std::string& written, const std::string& file) const;
  /// Whether a top package is written in a file of any spec read: a name under one that is not names a spec not read
  /// (REQ-00908-1).
  bool writes(const std::string& topPackage) const { return written_.count(topPackage) > 0; }
  /// Whether an identity written whole (with its package, p@m::X) names a spec that was not read (REQ-00908-1): its top
  /// package is written in no file read, and is not one letter off one that is, which is a misspelling to be said.
  bool namesUnread(const std::string& identity) const;
  /// Whether a text as written (a type, a call: std::unique_ptr<p@m::X>, p@m::F::of) holds a name that namesUnread
  /// (REQ-00961-1): what it stands for is unknown, so nothing is concluded from it.
  bool mentionsUnread(const std::string& text) const;
  /// The top packages written in the files read.
  const std::set<std::string>& written() const { return written_; }
  /// The spec a written name points into: x of x:ID, or the top package of x@m::X; "" for a name of neither form.
  static std::string specIn(const std::string& written);

 private:
  /// A folder as a path's start: without the slashes it may end with.
  static std::string trimmed(std::string folder);
  /// A folder's own name: the last part of its path.
  static std::string lastPart(const std::string& folder);
  /// The spec's name `x` of spec:ID names: a spec read by that name, or with one spec read, a top package it writes;
  /// false when none is.
  bool reads(const std::string& x) const;

  std::vector<std::string> names_;             ///< one per folder given, or none
  std::vector<std::string> folders_;           ///< the folders given, each the spec of the same place in names_
  std::map<std::string, std::string> byFile_;  ///< each file's spec, when several were read
  std::set<std::string> written_;              ///< every top package written
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_MODEL_SPECS_HPP
