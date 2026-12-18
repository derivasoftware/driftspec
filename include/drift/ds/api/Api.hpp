#ifndef DRIFTSPEC_API_API_HPP
#define DRIFTSPEC_API_API_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/bind/Fragments.hpp"
#include "drift/ds/bind/Notes.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace drift {
namespace ds {
namespace api {

/// The engine for a caller in the same process (DS-84): text in, the JSON of the command line out,
/// so a Python face, a language server or the command line itself see one contract. It reads the
/// language from the metamodel it is given, which outlives it (DS-341).
/// A workspace bound and not yet checked (DS-408): its model, what the binder noted for the check, and the files that
/// did not read whole. What a use case reads of it says which steps of the check run (IUseCase::needs).
struct Bound {
  model::Model model;
  bind::Notes notes;
  std::set<std::string> broken;
};

/// The block a file leaves open, read from its indentation (CST-00007-1, DS-304): the line that opens it, the first
/// line written outside it, and the opener. Empty when every block closes where it should.
struct Unclosed {
  int line = 0;   ///< the line that opens the block, 1-based
  int until = 0;  ///< the first line written outside it
  std::string opener;
};

class Api {
 public:
  /// `names`, when given, is the store every model it binds shares (DS-1322); else each model makes its own.
  explicit Api(const model::Metamodel& metamodel, std::shared_ptr<model::Names> names = nullptr)
      : metamodel_(metamodel), names_(std::move(names)) {}
  /// The findings of the workspace, then its counts: what `ds check --json` prints, built by report.
  std::string check(const Files& files) const;
  /// The files parsed, bound and checked, findings in file and line order: how every caller loads a
  /// workspace, the command line from a directory and the Api from texts (DS-120). The check runs only the
  /// steps its output reads (DS-376); `diagram` is the one a drawing draws.
  model::Model load(const std::vector<drift::core::parse::ParsedFile>& files, Output output = Output::Model,
                    const std::string& diagram = "") const;
  /// The first half of a load (DS-408): the files bound, each that does not read whole said where it stops; no step
  /// of the check run yet. `specs` are the folders of the workspaces given, the reader's own first: with two or more,
  /// each is a spec, its artefacts spec:ID (REQ-00906-1, REQ-00907-1).
  Bound bound(const std::vector<drift::core::parse::ParsedFile>& files, const std::vector<std::string>& specs = {}) const;
  /// The same, writing each file again from the fragment `fragments` holds of it where that stands for binding it,
  /// and leaving there each file's fragment for the next (DS-1255): the model is the single pass's.
  Bound bound(const std::vector<drift::core::parse::ParsedFile>& files, const std::vector<std::string>& specs,
              bind::Fragments& fragments) const;
  /// The second half: the model checked with the steps chosen, what only echoes a broken file withdrawn, the findings
  /// in file and line order. load is bound, then checked with the steps its output reads.
  model::Model checked(Bound bound, const check::Selection& selection) const;
  /// A use case run over the files given, its document described into a compact JSON sink (DS-459).
  std::string described(const std::string& useCase, const Files& files) const;
  /// The steps of the check a load runs for what it is to give, over the model as bound: the one place that
  /// chooses them (DS-376). Every step, but for a drawing: the relations the linker makes, the calls behaviour
  /// typing makes and the stereotypes derivation makes, and the rules when the diagram is a table written as
  /// rows and columns, whose cells are the rules' answers. Loaded for the answers of one question, what that question
  /// reads of `diagram`, its subject (DS-932); for any question, every step.
  static check::Selection stepsFor(Output output, const model::Model& bound, const std::string& diagram, const std::string& question = "");
  /// The findings, then the counts: entities declared, expected, relations, errors. The one shape of
  /// a check, printed by `ds check --json` and returned by check (DS-120).
  std::string report(const model::Model& model, bool pretty = false) const;
  /// The model with its relations, findings and metamodel: what `ds export` prints.
  std::string exportModel(const Files& files) const;
  /// What the grammar takes at a place of a text (0-based line and column): keywords, an
  /// annotation, a field; the words an editor completes with.
  static std::string expectedAt(const std::string& text, int line, int column);
  /// The severity table of the language (DS-379), as JSON: each severity's name, whether a finding of it fails, whether
  /// it is kept apart as coverage, and what an editor shows it as; in the order of Severity (DS-386).
  std::string severities() const;
  /// A diagram of the workspace in the format named, as Workspace::render draws it: svg, text (box characters),
  /// cells, layout or its render-IR, wrapped to a width (0: none); empty when there is no such diagram. Any other
  /// format throws drift::core::emit::NotImplemented, never a text drawing instead (DS-453).
  std::string render(const Files& files, const std::string& diagram, const std::string& format, int width) const;
  /// The viewer as one page, framed on the identities given (a diagram's, an entity's).
  std::string page(const Files& files, const std::string& title, const std::vector<std::string>& focus) const;
  /// Whether a parsed file gives E-SYNTAX when bound: it does not parse, or it nests deeper than kDeepest. A version
  /// reads with no E-SYNTAX exactly when none of its files does (DS-1248).
  static bool breaksSyntax(const drift::core::parse::ParsedFile& file);

 private:
  /// What bound and bound with fragments share: `fragments` is none when nothing is kept.
  Bound boundWith(const std::vector<drift::core::parse::ParsedFile>& files, const std::vector<std::string>& specs,
                  bind::Fragments* fragments) const;
  /// The block a file leaves open, read from its indentation (CST-00007-1, DS-304, DS-477).
  static Unclosed unclosedBlock(const std::string& text);
  /// The most blocks a file may nest, one inside the other (the Owner, 2026-12-04); our own files nest 8 at most.
  static constexpr int kDeepest = 400;
  /// The line where a file nests deeper than that, 0 when it does not (REQ-00785-1).
  static int tooDeepAt(const drift::core::parse::ParsedFile& file);
  /// The top packages a file writes, each by the first name of its path (`package app@render` writes app): what names
  /// the specs and tells a name of a spec not read (REQ-00906-1, REQ-00908-1).
  static std::vector<std::string> topPackagesOf(const drift::core::parse::ParsedFile& file);
  /// The character written where a file stops parsing when it is no ASCII one (é, ñ), whole; "" otherwise (DS-620).
  static std::string nonAsciiAt(const std::string& text, int line, int column);
  /// The errors of a file that are its own, in order: a closing brace left over or missing after another error is the
  /// block that error broke, and a second error on a line already said is the same mistake again (DS-654).
  static std::vector<drift::core::parse::FileError> independentErrors(const std::vector<drift::core::parse::FileError>& errors,
                                                                      const std::string& text);

  const model::Metamodel& metamodel_;
  std::shared_ptr<model::Names> names_;  ///< what the models it binds keep their names in; null: each its own
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_API_HPP
