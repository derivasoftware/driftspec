#ifndef DRIFTSPEC_APP_COMMANDS_HPP
#define DRIFTSPEC_APP_COMMANDS_HPP

#include <memory>
#include <string>
#include <vector>

#include "drift/core/render/Ir.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/app/ICommand.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/service/UseCase.hpp"

namespace drift {
namespace ds {
namespace app {

/// ds check <workspace> [--json] (UC-00001-1): the workspace opened for its findings and check-design run on it, the
/// report in the sink of the technology asked (DS-399), indented as ds check --json has always printed it (DS-398).
class CheckCommand : public ICommand {
 public:
  explicit CheckCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "check"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  std::string workspace_;
  std::vector<std::string> with_;  ///< --with: the other workspaces read beside it, each a spec (REQ-00906-1)
  std::size_t jobs_ = 1;           ///< -j, --jobs: files parsed at once, one unless asked (REQ-00522-1)
  bool json_ = false;
  bool all_ = false;  ///< --all: every breach of a rule its own finding (DS-1140)
  /// The workspaces its last run opened, kept as long as the command: the process that ends after it hands the memory
  /// back to the system whole, not block by block (DS-1231).
  mutable std::vector<std::unique_ptr<api::Workspace>> opened_;
};

/// ds export <workspace> (UC-00005-1): the workspace opened whole and hand-model run on it, the model as indented
/// JSON, written whole or not at all.
class ExportCommand : public ICommand {
 public:
  explicit ExportCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "export"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  std::string workspace_;
  std::vector<std::string> with_;  ///< --with: the other workspaces read beside it, each a spec (REQ-00906-1)
  std::string tests_;              ///< --tests: the file with the tests that cite each verification (REQ-01770-1)
  std::size_t jobs_ = 1;           ///< -j, --jobs: files parsed at once, one unless asked (REQ-00522-1)
  /// The workspaces its last run opened, kept as long as the command: the process that ends after it hands the memory
  /// back to the system whole, not block by block (DS-1231).
  mutable std::vector<std::unique_ptr<api::Workspace>> opened_;
};

/// ds delta match|changes <before> <after> (DS-1037, REQ-01478-1; DS-1099, REQ-01540-1): two folders read as two versions
/// of one design, each checked whole. match: which entity of the first is which of the second, as driftcore's ladder
/// pairs them with ds's hints, each pair with what found it. changes: what changed from the first to the second, read
/// through those pairs, with W-REVISION-STALE on an approved artefact changed under its revision. Indented JSON. ds reads folders only; the
/// caller hands the versions (a git worktree or archive), as with every drift tool.
class DeltaCommand : public ICommand {
 public:
  explicit DeltaCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "delta"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  std::string action_;    ///< what of the delta: match or changes
  std::string before_;    ///< the folder of the version before
  std::string after_;     ///< the folder of the version after
  std::size_t jobs_ = 1;  ///< -j, --jobs: files parsed and entities matched at once; the output is the same
  /// The workspaces its last run opened, kept as long as the command: the process that ends after it hands the memory
  /// back to the system whole, not block by block (DS-1231).
  mutable std::vector<std::unique_ptr<api::Workspace>> opened_;
};

/// ds history <workspace> [<from>..<to>] [-f html|json] (DS-1082, REQ-01510-1): the workspace's versions along its git
/// first-parent line, read from git without touching the work tree, through api::History, written once: as the last
/// version's page carrying the global map and the replay, or as JSON (the boxes' lives and one tick per step).
class HistoryCommand : public ICommand {
 public:
  explicit HistoryCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "history"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  std::string workspace_;
  std::string range_;  ///< <from>..<to>, <from>.. or <to>; "" for the whole line to HEAD
  std::string format_ = "html";
  std::string output_;
  std::size_t jobs_ = 1;  ///< -j, --jobs: files parsed and entities matched at once; the output is the same
  /// The workspaces its last run opened, kept as long as the command: the process that ends after it hands the memory
  /// back to the system whole, not block by block (DS-1231).
  mutable std::vector<std::unique_ptr<api::Workspace>> opened_;
};

/// ds render <workspace|ir.json> [diagram] [-f ...] (UC-00002-2): the workspace opened for what the format shows of
/// it (the viewer reads every step of the check, a drawing only what it draws, DS-376) and see-design run on it for
/// every format: the scene and the page, a diagram's IR, layout and cells, and its drawings in svg and text, each in
/// the sink of its technology, with every option the command line was given (DS-474). The door draws nothing of a
/// workspace and holds no model; what it draws itself is a render-IR document someone else produced, which has no
/// workspace and no use case. -o writes to a file.
class RenderCommand : public ICommand {
 public:
  RenderCommand(const model::Metamodel& metamodel, const render::Look& look) : metamodel_(metamodel), look_(look) {}
  std::string name() const override { return "render"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  /// A render-IR document, drawn as -f names: it has no workspace, so the viewer has none to show.
  service::Outcome document() const;
  /// What see-design is asked: the format, the diagram, the width, whether the terminal shows colour, the workspace as
  /// it was given and that a diagram is drawn only of what read whole (DS-433), and for the page its title, a reader's
  /// stylesheet and whether it is embedded and how tall.
  service::Request request() const;
  /// A render-IR document drawn as -f names: its layout, its cells, or a drawing in svg or text (DS-458).
  std::string draw(const drift::core::render::IrDocument& ir) const;
  /// The outcome, once the text is written where -o says; unwritten when the file cannot be.
  service::Outcome written(const std::string& text, const std::string& end, const service::Outcome& outcome) const;

  const model::Metamodel& metamodel_;
  const render::Look& look_;  ///< the style and notation a render-IR document is drawn in, made once where the command starts (DS-393)
  std::string input_;
  std::vector<std::string> with_;  ///< --with: the other workspaces read beside it, each a spec (REQ-00906-1)
  std::size_t jobs_ = 1;           ///< -j, --jobs: files parsed at once, one unless asked (REQ-00522-1)
  std::string diagram_;
  std::string format_ = "html";
  std::string output_;
  std::string css_;
  std::string tests_;  ///< --tests: the file with the tests that cite each verification (REQ-01770-1)
  int width_ = 0;
  int height_ = 640;
  bool embed_ = false;
  /// The workspaces its last run opened, kept as long as the command: the process that ends after it hands the memory
  /// back to the system whole, not block by block (DS-1231).
  mutable std::vector<std::unique_ptr<api::Workspace>> opened_;
};

/// ds query <workspace> <question> [subject] [--json] (UC-00004-1): the workspace opened for its answers and ask-model
/// run on it, the answers in the sink of the technology asked; asked for JSON, an error is an answer too.
class QueryCommand : public ICommand {
 public:
  explicit QueryCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "query"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  std::string workspace_;
  std::vector<std::string> with_;  ///< --with: the other workspaces read beside it, each a spec (REQ-00906-1)
  std::size_t jobs_ = 1;           ///< -j, --jobs: files parsed at once, one unless asked (REQ-00522-1)
  std::string question_;
  std::string subject_;
  bool json_ = false;
  /// The workspaces its last run opened, kept as long as the command: the process that ends after it hands the memory
  /// back to the system whole, not block by block (DS-1231).
  mutable std::vector<std::unique_ptr<api::Workspace>> opened_;
};

/// ds manual [topic] [--json] (UC-00006-1): learn-language run over no design, the page as it is printed or as JSON.
class ManualCommand : public ICommand {
 public:
  explicit ManualCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "manual"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  std::string topic_;
  bool json_ = false;
};

/// ds skill print | ds skill install [--dir PATH] (DS-898): the manual's skill on how to use ds, as learn-language gives
/// it, printed for the agent to put where it decides, or written as SKILL.md in ~/.claude/skills/driftspec or --dir.
class SkillCommand : public ICommand {
 public:
  explicit SkillCommand(const model::Metamodel& metamodel) : metamodel_(metamodel) {}
  std::string name() const override { return "skill"; }
  std::string summary() const override;
  void declare(CLI::App& sub) override;
  service::Outcome run() const override;

 private:
  const model::Metamodel& metamodel_;
  CLI::App* install_ = nullptr;  ///< ds skill install: parsed when it was asked
  std::string dir_;              ///< --dir: where SKILL.md goes; "" is ~/.claude/skills/driftspec
};

}  // namespace app
}  // namespace ds
}  // namespace drift

#endif  // DRIFTSPEC_APP_COMMANDS_HPP
