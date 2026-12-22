#ifndef DRIFTSPEC_SERVICE_USECASES_HPP
#define DRIFTSPEC_SERVICE_USECASES_HPP

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Walkthrough.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/scene/Scene.hpp"
#include "drift/ds/service/UseCase.hpp"

namespace drift {
namespace ds {
namespace service {

/// UC-00001-1, check a design: its report, as interface check-design's report() promises.
class CheckDesign : public IUseCase {
 public:
  explicit CheckDesign(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  check::Report report(const model::Model& model) const;
  std::string name() const override { return "check-design"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;

 private:
  const model::Metamodel& metamodel_;
};

/// UC-00002-2, see a design: the viewer's scene or its page, or one diagram drawn, as interface see-design's viewer()
/// and diagram() promise (DS-474). Asked format json (the scene) or html (the page, framed on what the diagram asked
/// shows, or on the identities of focus), or a diagram's layout, cells, ir, svg or text. Every drawing is drawn here,
/// so no door draws: the structure is described into the sink lent, a drawing and the page handed to it as a verbatim
/// text, written in its technology.
class SeeDesign : public IUseCase {
 public:
  explicit SeeDesign(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  drift::core::scene::SceneDocument viewer(const model::Model& model) const;
  /// The diagram's render-IR; empty when the workspace has no diagram of that name.
  std::optional<drift::core::render::IrDocument> diagram(const model::Model& model, const std::string& name) const;
  /// What the diagram reads that did not read whole (DS-433), said finding by finding and then why it is not drawn,
  /// naming `workspace` as it was given; "" when it read whole.
  std::string unread(const model::Model& model, const std::string& name, const std::string& workspace) const;
  std::string name() const override { return "see-design"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;
  /// What a scene's style rules leave to say (DS-1336): a rule left out and one that matches nothing, a line each,
  /// warning: FILE:LINE: what; "" for a scene with no rules or none to say. The scene is written all the same.
  static std::string warnings(const drift::core::scene::SceneDocument& document);

 private:
  /// The viewer as one page around the scene (DS-126), handed to the sink as a verbatim text: framed on what the
  /// diagram asked shows (no-diagram when there is none) or on the identities of focus, titled, with a reader's
  /// stylesheet, embedded and how tall as the request says.
  Outcome page(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const;
  /// The report (DS-197): one page with every requirement and every diagram drawn, in the viewer's look, titled as asked
  /// or after the workspace, with a reader's stylesheet over it.
  Outcome report(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const;
  /// The requirements of a selection as CSV or a Markdown table (DS-195): no-diagram when the diagram asked is none.
  Outcome table(const model::Model& model, const std::string& format, const Request& request, drift::core::emit::ISink& sink) const;
  /// One diagram in the format asked: its IR, layout and cells described into the sink, its drawing in svg or text
  /// handed to it as a verbatim text. Asked whole, one that reads a file that did not read whole is not drawn (DS-433).
  Outcome drawn(const model::Model& model, const std::string& format, const Request& request, drift::core::emit::ISink& sink) const;
  /// A walkthrough as text (DS-857): its title, then each step numbered, with the diagram it shows and what it says.
  static std::string steps(const model::Walkthrough& walk);
  /// A diagram drawn in svg, through render's Drawings (DS-470), or in text, wrapped to the width asked and in colour
  /// when asked.
  std::string picture(const drift::core::render::IrDocument& document, const std::string& format, const Request& request) const;
  /// What the reader of a drawing is told beside it (REQ-00760-1, REQ-00762-1): that it is empty and why, and that its kind is none
  /// the language has, so it is drawn as classes; "" when neither.
  std::string warning(const drift::core::render::IrDocument& document) const;
  /// The formats it is asked in, for a message.
  static std::vector<std::string> formats();

  const model::Metamodel& metamodel_;
  const render::Look look_;  ///< the style and notation its drawings are measured and drawn in, made once with it (DS-393, DS-647)
};

/// UC-00004-1, ask the model: the answers to a question about a subject, as interface ask-model's ask() promises.
class AskModel : public IUseCase {
 public:
  explicit AskModel(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::vector<query::Answer> ask(const model::Model& model, const std::string& question, const std::string& subject) const;
  std::string name() const override { return "ask-model"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  /// The steps `question` about `subject` reads of a model as bound (DS-932): what needs asks, and what a workspace made
  /// for one question's answers checks (Api::stepsFor).
  static check::Selection stepsOf(const model::Model& bound, const std::string& question, const std::string& subject);
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;

 private:
  const model::Metamodel& metamodel_;
};

/// UC-00005-1, hand the model to another tool: the whole model, as interface hand-model's model() promises.
class HandModel : public IUseCase {
 public:
  explicit HandModel(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "hand-model"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;

 private:
  const model::Metamodel& metamodel_;
};

/// UC-00006-1, learn the language: a page of the manual, as interface learn-language's page() promises. It reads no
/// design: the model it is given is not read.
class LearnLanguage : public IUseCase {
 public:
  explicit LearnLanguage(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  /// The page of `topic` ("" for the index); empty when the manual has none.
  std::string page(const std::string& topic) const;
  std::string name() const override { return "learn-language"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;

 private:
  const model::Metamodel& metamodel_;
};

/// UC-00007-1, edit a design: what the editor asks the engine, the words that may come at a place of a text, as
/// interface edit-design's expectedAt() promises. It reads no model.
class EditDesign : public IUseCase {
 public:
  std::vector<std::string> expectedAt(const std::string& text, int line, int column) const;
  std::string name() const override { return "edit-design"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;
};

/// UC-00008-1, play a design in the browser (DS-460): what the playground receives for each edit, one document. Asked
/// for the design (part "design", the default), the files' artefacts as rows, their diagrams in the order written, each
/// drawn as render draws it in svg with what it takes, the identities declared and where each is written, and the report
/// as ds check --json writes it; asked for the manual (part "manual"), a page of it or, for "", its guides and topics,
/// in the playground's own record. Every record's fields in byte order.
class PlayDesign : public IUseCase {
 public:
  explicit PlayDesign(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "play-design"; }
  check::Selection needs(const model::Model& bound, const Request& request) const override;
  Outcome run(const model::Model& model, const Request& request, drift::core::emit::ISink& sink) const override;

 private:
  /// A page of the manual, or with "" its guides and topics, as the playground reads it (DS-272).
  void manual(const std::string& topic, drift::core::emit::ISink& sink) const;
  /// The artefacts as rows: what each one refines, what keeps it, what proves it; each kind named by the metamodel.
  void artefacts(const model::Model& model, drift::core::emit::ISink& sink) const;
  /// The diagrams in the order they are written, file then line, each drawn as svg with what it takes.
  void diagrams(const model::Model& model, int width, drift::core::emit::ISink& sink) const;
  /// Every walkthrough of the design, each step as a player plays it (DS-696): what it shows, the behaviour a sequence
  /// step replays, what it lights, where its coach points and what it says.
  void walkthroughs(const model::Model& model, drift::core::emit::ISink& sink) const;

  const model::Metamodel& metamodel_;
  const render::Look look_;  ///< the style and notation its drawings are drawn in, made once with it (DS-393, DS-647)
};

/// The one place that names the use cases (DS-407): made over the metamodel the use cases are written in and handed,
/// by reference, to what asks for them by name (a door, the workspace, DS-408): its dependencies are aggregated where
/// it is made, as the Owner's pattern has it.
class UseCaseFactory {
 public:
  /// Over `metamodel`, which outlives it and every use case it makes.
  explicit UseCaseFactory(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  /// The use case of that name; drift::core::emit::NotImplemented when there is none.
  std::unique_ptr<IUseCase> of(const std::string& name) const;
  /// The metamodel its use cases are written in.
  const model::Metamodel& metamodel() const { return metamodel_; }
  /// The names of every use case, in the order of their UCs.
  static std::vector<std::string> names();

 private:
  const model::Metamodel& metamodel_;
};

}  // namespace service
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_SERVICE_USECASES_HPP
