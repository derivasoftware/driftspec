#ifndef DRIFTSPEC_API_WORKSPACE_HPP
#define DRIFTSPEC_API_WORKSPACE_HPP

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "drift/core/delta/IMatchHints.hpp"
#include "drift/core/delta/Print.hpp"
#include "drift/core/emit/Sink.hpp"
#include "drift/core/exec/ExecutorFactory.hpp"
#include "drift/core/exec/IExecutor.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/viewer/DeltaOverlay.hpp"
#include "drift/ds/api/CitedTests.hpp"
#include "drift/ds/api/Comparison.hpp"
#include "drift/ds/bind/Fragments.hpp"
#include "drift/ds/check/Selection.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/service/UseCases.hpp"

namespace drift {
namespace ds {
namespace api {

/// A workspace as text: each .ds file by its path, as an editor holds it (saved or not).
using Files = std::map<std::string, std::string>;

/// What a workspace is loaded to give (DS-376), which says which steps of the check its load runs: the findings (ds
/// check), the whole model (ds export, and a workspace kept for many questions), the answers of a query, the viewer
/// (its page or its scene) or one diagram drawn (svg, text, cells, the IR or its layout). The Api chooses the steps.
enum class Output { Findings, Model, Answers, Viewer, Drawing };

/// A workspace loaded once (DS-173): its files and its model, parsed, bound and checked, kept for as
/// many questions as the caller asks. Its questions are the engine's own: what the index answers in
/// one hop, a behaviour's tree, path and walk, what ds query answers and a diagram takes, a diagram
/// drawn and the viewer, and what changed from another version. Every answer is a document, a copy
/// written as JSON (or the drawing asked for): the caller can neither change the model nor be left
/// holding what a later load moves. Several may be loaded at once; each keeps its own model.
class Workspace {
 public:
  /// The files loaded in the language of `metamodel`, which outlives it (DS-341) and which it hands each reader of
  /// the model it asks (DS-351), for what it is to give (DS-376): every question, unless it is loaded to draw one
  /// diagram; then only the drawing of that diagram is an answer.
  /// `jobs` is how many of its files it parses at once (REQ-00522-1): one unless the caller asks for more, the same
  /// result whatever the number. `folder` is the workspace folder its files were read from, as its door was given it:
  /// every drawing names each file from there (REQ-00763-1); "" when the files were named by the caller. Made for the
  /// answers of one `question`, about `diagram` as its subject, it checks only what that question reads (DS-932).
  /// `specs` are the folders of the workspaces its files were read from, its own first: with two or more, each is a
  /// spec (REQ-00906-1). `names`, when given, is the store its models share with others: a history's (DS-1322).
  static Workspace madeFor(const model::Metamodel& metamodel, const Files& files, Output output = Output::Model,
                           const std::string& diagram = "", std::size_t jobs = 1, const std::string& folder = "",
                           const std::string& question = "", const std::vector<std::string>& specs = {},
                           std::shared_ptr<model::Names> names = nullptr);
  /// A workspace that lives as long as its caller (DS-408): made by aggregating the use cases it serves (the factory,
  /// one reference to the metamodel, kept as it is given) and through them the metamodel, which outlives it; it holds
  /// no design until reload gives it files, and loads what each use case it runs needs.
  explicit Workspace(const service::UseCaseFactory& useCases);
  /// The workspace loaded again from the files given, for what it was loaded to give, without being made anew (DS-420):
  /// a file whose text is the one it holds is not parsed again; the model is bound and checked again whole. What a
  /// caller asked before is a copy and stays as it was.
  /// With `delta` (the default), delta() is what changed in the model it checks since the model it held before
  /// (REQ-01408-2, DS-1036): both written as facts and printed, the new print kept for the next reload, the one before
  /// taken when none is kept. Without it, nothing is printed and delta() is "null": a caller that never asks pays
  /// nothing. A workspace that checks only when a use case asks has no model at its reload and gives "null".
  void reload(const Files& files, bool delta = true);
  /// The tests that cite its verifications (REQ-01770-2), written on the model it holds and on every one it checks
  /// after: a verification shows them after the ones it lists.
  void cite(CitedTests tests);
  /// Takes what `other` read last for its next reload (DS-1255): its fragments, moved and not copied, so two
  /// workspaces read one after the other keep one set between them; and its parsed files, whose trees are shared, so
  /// a file whose text is the same is the same tree its fragment was bound from.
  void takeFragmentsOf(Workspace& other) {
    if (other.fragments_.empty()) return;  // it holds none: handed on already, or it never bound
    fragments_ = std::move(other.fragments_);
    other.fragments_ = bind::Fragments();
    parsed_ = other.parsed_;
  }
  /// What the last reload changed, as JSON through driftcore's emit (drift::core::delta::ModelDelta); "null" when it
  /// printed nothing.
  const std::string& delta() const { return delta_; }
  /// Which entity of `before`, another version of the design checked as this one is, is which of this one (DS-1037,
  /// REQ-01478-1): driftcore's ladder over both models written as facts, with ds's hints, through the executor its
  /// files are parsed with; the correspondence as indented JSON through emit, each pair with what found it.
  std::string matchedFrom(const Workspace& before) const;
  /// What changed from `before`, another version of the design checked as this one is, to this one (DS-1099,
  /// REQ-01540-1), as indented JSON through emit: "changes", driftcore's DeltaOverlay of the two models written as facts,
  /// read through the ladder's pairs with ds's hints (one mark per entity: added, changed with its fields, moved,
  /// renamed, revised, merged or removed; the relations added and removed; the findings that appeared, went or changed,
  /// each with its cause), its two ticks naming `beforeName` and `afterName`; and "findings", W-REVISION-STALE on each
  /// approved artefact whose claim changed under its revision (REQ-01542-1).
  std::string changesFrom(const Workspace& before, const std::string& beforeName, const std::string& afterName) const;
  /// The same changes as driftcore's DeltaOverlay itself, for a caller that reads its marks (DS-1153, REQ-01610-1): a
  /// design's line reads each step's marks to say what changed and to draw the boxes it touched.
  drift::core::viewer::DeltaOverlay overlayFrom(const Workspace& before, const std::string& beforeName, const std::string& afterName) const;
  /// The same overlay from two versions already written as facts and printed, and the ladder's pairs between them: what
  /// overlayFrom computes once it has them, for a caller that keeps each version's facts and print from one step to the
  /// next (a design's line, DS-1246) and has the pairs from its timeline's step, not matched again (DS-1279).
  static drift::core::viewer::DeltaOverlay overlayOf(const drift::core::delta::Correspondence& pairs,
                                                     const drift::core::facts::FactBase& was, const drift::core::delta::Print& wasPrint,
                                                     const drift::core::facts::FactBase& now, const drift::core::delta::Print& nowPrint,
                                                     const std::string& beforeName, const std::string& afterName);
  /// Run the use case of that name over the design it holds (DS-408), describing into the sink it is lent: the model is
  /// bound once per reload and checked with every step the use cases asked of it so far (a load cannot take more steps
  /// once checked, so one that needs more is bound again from the parsed files, never parsed again).
  service::Outcome run(const std::string& name, const service::Request& request, drift::core::emit::ISink& sink);
  /// What run does before the use case describes (DS-459): the model loaded with what it needs. A door that must
  /// describe holding a lock it does not hold while loading (the Python face, the GIL) prepares first, then runs.
  void prepare(const std::string& name, const service::Request& request);
  /// The steps its model is checked with: every one the use cases it ran asked for (DS-408).
  const check::Selection& selection() const { return selection_; }
  /// How many times it bound and checked its files: once a reload, and once more for a use case that needed more.
  std::size_t loads() const { return loads_; }
  /// The model it keeps, for a caller in this process.
  const model::Model& model() const { return model_; }

  /// The whole model, as ds export writes it; the check, as ds check --json writes it.
  std::string exportModel() const;
  std::string report() const;

  /// One entity, as the export writes it; "null" when nothing has that identity.
  std::string find(const std::string& id) const;
  /// Where each field of an entity is written, in the order written, for a caller that writes its file (REQ-01772-1);
  /// an empty list when it writes none or nothing has that identity.
  std::string places(const std::string& id) const;
  /// The relations that leave, reach or touch an entity, as the export writes them, in the order stated.
  std::string from(const std::string& id) const;
  std::string to(const std::string& id) const;
  std::string touching(const std::string& id) const;
  /// Identities: what a scope declares, what holds an entity, what it holds; the declared revision.
  std::string members(const std::string& scope) const;
  std::string parent(const std::string& id) const;
  std::string children(const std::string& id) const;
  std::string revisionOf(const std::string& artefact) const;

  /// A behaviour's tree: its messages in the order written, its frames with what each holds.
  std::string tree(const std::string& sequence) const;
  /// The messages a scenario's path takes ("*" every branch, "" the default), and where each goes on.
  std::string steps(const std::string& sequence, const std::string& path) const;
  /// A behaviour walked into what its calls enter, down to a depth.
  std::string walk(const std::string& sequence, const std::string& path, int depth) const;

  /// A question of ds query, answered as ds query --json does; what a diagram takes.
  std::string ask(const std::string& question, const std::string& subject) const;
  std::string shows(const std::string& diagram) const;

  /// A diagram drawn in a format (svg, text, cells, ir, layout), as see-design draws it (DS-474); "" when there is no
  /// such diagram. A format that is none of them is a pair ds does not write: drift::core::emit::NotImplemented, naming the diagram
  /// and the format (DS-398). With page, the surface of a workspace made with madeFor: see-design over the model it
  /// holds, with no prepare, so a long-lived one, whose model is stale until a use case runs, asks run instead.
  std::string render(const std::string& diagram, const std::string& format, int width) const;
  /// The boxes given (identities of classes, interfaces, enums, dataclasses) drawn by ds as one class diagram in svg, at
  /// that width, as see-design draws a diagram that includes them (DS-1153, REQ-01610-1): over a copy of the model with
  /// that diagram declared in it, so the workspace is checked once and holds no diagram it was not written with; ""
  /// when none is given or none is drawn.
  std::string drawnBoxes(const std::vector<std::string>& boxes, int width) const;
  /// For a step of a design's line (DS-1153, REQ-01610-1), the model's answers a door may not read for itself: the box
  /// an entity is drawn in (itself when its kind is one of `boxKinds`, else the nearest such one above it; "" when none
  /// holds it), ...
  std::string boxOf(const std::string& key, const std::set<std::string>& boxKinds) const;
  /// ... a field of an entity as the Delta tab shows it, its parent, kind, name and flags beside its own fields
  /// (`out_found` false when the entity or the field is not there), ...
  std::string fieldOf(const std::string& key, const std::string& field, bool& out_found) const;
  /// ... an entity's simple name ("" when there is none), and how many entities the model holds.
  std::string nameOf(const std::string& key) const;
  std::size_t entityCount() const;
  /// Whether an entity's field is a list in the language (names or patterns separated by commas, an enum's values),
  /// rather than prose that happens to hold commas.
  bool listsField(const std::string& key, const std::string& field) const;
  /// The viewer as one page, framed on the identities given, as see-design writes it (DS-474).
  std::string page(const std::string& title, const std::vector<std::string>& focus, bool line = false) const;

 private:
  /// The checked model it answers from until the next one, the cited tests written on it.
  void keep(model::Model model);
  /// The cited tests on the model it holds, after the ones each verification lists; a name that is no verification of
  /// it is left out.
  void writeCited();
  /// This version compared with `before`, for changesFrom and overlayFrom.
  Comparison compared(const Workspace& before) const;
  /// The files given parsed, each one the workspace holds with the same text kept as it was parsed (DS-420).
  void parse(const Files& files);
  /// The model it holds, written as facts and printed (DS-1036).
  drift::core::delta::Print printed() const;
  /// The files it holds, as parsed, in the order of their paths.
  std::vector<drift::core::parse::ParsedFile> files() const;
  /// Texts as a JSON list; one text as a JSON string; relations as the export writes them.
  static std::string texts(const std::vector<std::string>& list);
  static std::string text(const std::string& value);
  std::string relations(const std::vector<model::Relation>& relations) const;
  /// A query's answers described in JSON, as ds query --json writes them (DS-398).
  static std::string answers(const std::vector<query::Answer>& answers);
  /// see-design run over the model it holds, for render and page (DS-474): a BadRequest, which only a bug in the request
  /// they build could raise, is said as the NotImplemented render promises.
  service::Outcome seen(const service::Request& request, drift::core::emit::ISink& sink) const;

  const service::UseCaseFactory useCases_;  ///< the use cases it serves, aggregated (DS-408)
  const model::Metamodel& metamodel_;
  Output output_;
  std::string diagram_;
  std::string folder_;              ///< the workspace folder its files were read from, or "" (REQ-00763-1)
  std::string question_;            ///< the one question it was made to answer, or "" (DS-932)
  std::vector<std::string> specs_;  ///< the folders of the workspaces given, its own first (REQ-00906-1)
  /// what its files are parsed through: driftcore's sequential executor unless more jobs were asked (REQ-00522-1)
  std::shared_ptr<const drift::core::exec::IExecutor> executor_ = drift::core::exec::ExecutorFactory::of();
  bool given_ = false;  ///< made for an output (the doors before DS-409): every reload checks what that output reads
  std::map<std::string, drift::core::parse::ParsedFile> parsed_;  ///< each file as it was last parsed, by its path
  bind::Fragments fragments_;  ///< each file as it was last bound, beside its parse: written again while it reads the same (DS-1255)
  check::Selection selection_ = check::Selection::of({});  ///< the steps its model is checked with
  bool stale_ = true;                                      ///< the files changed since its model was checked, or it was never checked
  std::size_t loads_ = 0;
  std::shared_ptr<model::Names> names_ = std::make_shared<model::Names>();  ///< every model it builds keeps its names here (DS-1322)
  model::Model model_;
  CitedTests cited_;                                ///< the tests that cite its verifications (REQ-01770-2)
  std::optional<drift::core::delta::Print> print_;  ///< the model as the last reload printed it (DS-1036)
  std::string delta_ = "null";
};

/// How an identity is written (model/Identity), asked from another language rather than copied
/// into it (DS-173).
class Identity {
 public:
  static std::string qualify(const std::string& scope, const std::string& name);
  static std::string outer(const std::string& scope);
  static std::string boxOf(const std::string& scope);
  static std::string packageOf(const std::string& scope);
  static std::string behaviourOf(const std::string& id);
  static std::string subjectOf(const std::string& id);
  static std::string scenarioOf(const std::string& id);
  static std::string withoutRevision(const std::string& id);
};

}  // namespace api
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_API_WORKSPACE_HPP
