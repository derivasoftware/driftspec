#include <gtest/gtest.h>

#include <CLI/CLI.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <nlohmann/json.hpp>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/app/CommandFactory.hpp"
#include "drift/ds/app/Commands.hpp"
#include "drift/ds/app/ICommand.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/render/Look.hpp"

namespace {

/// Each verb of ds as CommandFactory makes it (DS-409): declared on a subcommand, parsed, run over a workspace it opens,
/// what it was asked for on stdout, and its use case's outcome, or the door's own, with what that outcome says.
class Commands : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();
  const drift::ds::app::CommandFactory factory{metamodel, look};
  const std::string hola = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";

  /// How a verb ended, and what it wrote on stdout.
  struct Ended {
    drift::ds::service::Outcome outcome;
    std::string out;
  };

  /// The verb `words` names, declared on its subcommand as the command line declares it, parsed and run.
  Ended run(const std::vector<std::string>& words) const {
    const std::unique_ptr<drift::ds::app::ICommand> command = factory.of(words.front());
    CLI::App app{"ds"};
    command->declare(*app.add_subcommand(command->name(), command->summary()));
    std::vector<std::string> reversed(words.rbegin(), words.rend());  // CLI11 takes a vector backwards
    app.parse(reversed);
    ::testing::internal::CaptureStdout();
    const drift::ds::service::Outcome outcome = command->run();
    return {outcome, ::testing::internal::GetCapturedStdout()};
  }
};

class TestCommandFactory : public Commands {};

TEST_F(TestCommandFactory, TheFactoryNamesEveryVerbInTheOrderOfTheHelpAndAnyOtherIsNotImplemented) {
  EXPECT_EQ(drift::ds::app::CommandFactory::names(),
            (std::vector<std::string>{"check", "export", "delta", "history", "render", "query", "manual", "skill"}));
  for (const auto& name : drift::ds::app::CommandFactory::names()) {
    EXPECT_EQ(factory.of(name)->name(), name);
    EXPECT_FALSE(factory.of(name)->summary().empty()) << name;
  }
  EXPECT_THROW(factory.of("teleport"), drift::core::emit::NotImplemented);
}

class TestCheckCommand : public Commands {};

TEST_F(TestCheckCommand, AWorkspaceIsCheckedAndAPathThatHoldsNoDesignIsTheDoorsBadUsage) {
  const Ended checked = run({"check", hola, "--json"});
  EXPECT_EQ(checked.outcome.name, "default");
  EXPECT_EQ(nlohmann::json::parse(checked.out)["errors"], 0);
  const Ended none = run({"check", hola + "/no-such-thing"});
  EXPECT_EQ(none.outcome.name, "bad-usage");
  EXPECT_EQ(none.outcome.message, "cannot read " + hola + "/no-such-thing: it does not exist");
  EXPECT_EQ(none.out, "");
}

class TestExportCommand : public Commands {};

TEST_F(TestExportCommand, TheModelIsWrittenAsJsonAndAPathThatHoldsNoDesignIsNoWorkspace) {
  const Ended exported = run({"export", hola});
  EXPECT_EQ(exported.outcome.name, "default");
  EXPECT_EQ(nlohmann::json::parse(exported.out)["version"], metamodel.version());
  EXPECT_EQ(run({"export", hola + "/no-such-thing"}).outcome.name, "no-workspace");
}

class TestDeltaCommand : public Commands {};

/// A version matched against itself pairs every element with itself, by its key or, a step, by its place, and leaves
/// none unpaired; a path that holds no
/// design is no-workspace, and so is the other side's (REQ-01478-1).
TEST_F(TestDeltaCommand, AVersionMatchedAgainstItselfPairsEveryElementWithItselfAndAPathWithoutADesignIsNoWorkspace) {
  const Ended matched = run({"delta", "match", hola, hola});
  EXPECT_EQ(matched.outcome.name, "default");
  const auto doc = nlohmann::json::parse(matched.out);
  ASSERT_FALSE(doc["pairs"].empty());
  for (const auto& p : doc["pairs"]) {
    EXPECT_EQ(p["before"], p["after"]);
    EXPECT_TRUE(p["rule"] == "key" || p["rule"] == "aligned") << p["rule"];
  }
  EXPECT_TRUE(doc["unpaired"]["before"].empty());
  EXPECT_TRUE(doc["unpaired"]["after"].empty());
  EXPECT_EQ(run({"delta", "match", hola + "/no-such-thing", hola}).outcome.name, "no-workspace");
  EXPECT_EQ(run({"delta", "match", hola, hola + "/no-such-thing"}).outcome.name, "no-workspace");
}

class TestRenderCommand : public Commands {};

TEST_F(TestRenderCommand, ADiagramIsDrawnAndOneTheWorkspaceLacksIsNoDiagram) {
  const Ended drawn = run({"render", hola, "CL_Hola", "-f", "svg"});
  EXPECT_EQ(drawn.outcome.name, "default");
  EXPECT_EQ(drawn.out.rfind("<svg", 0), 0u);
  const Ended cells = run({"render", hola, "CL_Hola", "-f", "cells"});  // see-design's
  EXPECT_EQ(cells.outcome.name, "default");
  EXPECT_TRUE(nlohmann::json::parse(cells.out).is_object());
  for (const std::string format : {"cells", "svg", "html"}) {
    const Ended missing = run({"render", hola, "CL_Nowhere", "-f", format});
    EXPECT_EQ(missing.outcome.name, "no-diagram") << format;
    EXPECT_EQ(missing.outcome.message, "no diagram named CL_Nowhere") << format;
    EXPECT_EQ(missing.out, "") << format;
  }
  const Ended which = run({"render", hola, "-f", "text"});
  EXPECT_EQ(which.outcome.name, "bad-usage");
}

TEST_F(TestRenderCommand, ARenderIrDocumentIsDrawnAsItCameAndTheViewerNeedsAWorkspace) {
  const Ended ir = run({"render", hola, "CL_Hola", "-f", "ir"});
  ASSERT_EQ(ir.outcome.name, "default");
  const auto file = std::filesystem::path(::testing::TempDir()) / ("hola-" + std::to_string(std::random_device{}()) + ".ir.json");
  std::ofstream(file, std::ios::binary) << ir.out;
  EXPECT_EQ(run({"render", file.string(), "-f", "svg"}).outcome.name, "default");
  const Ended viewer = run({"render", file.string(), "-f", "html"});
  EXPECT_EQ(viewer.outcome.name, "bad-usage");
  EXPECT_EQ(viewer.outcome.message, "a render-IR document draws as svg, text, cells or layout; the viewer needs a workspace");
  const Ended report = run({"render", file.string(), "-f", "report"});  // the report reads a workspace too (DS-197)
  EXPECT_EQ(report.outcome.name, "bad-usage");
  EXPECT_EQ(report.outcome.message, "a render-IR document draws as svg, text, cells or layout; the report needs a workspace");
  std::filesystem::remove(file);  // a file of its own per run, removed after (DS-1156)
}

class TestQueryCommand : public Commands {};

TEST_F(TestQueryCommand, AQuestionIsAnsweredAndAnUnknownOneSaysWhatIsAskedAsJsonToo) {
  const Ended answered = run({"query", hola, "diagrams"});
  EXPECT_EQ(answered.outcome.name, "default");
  EXPECT_NE(answered.out.find("CL_Hola"), std::string::npos);
  const Ended unknown = run({"query", hola, "weather"});
  EXPECT_EQ(unknown.outcome.name, "unknown-question");
  EXPECT_EQ(unknown.outcome.message.rfind("weather: not a question ds answers\nquestions: ", 0), 0u);
  EXPECT_EQ(unknown.out, "");  // as text, the error is only said
  const Ended asJson = run({"query", hola, "weather", "--json"});
  EXPECT_EQ(asJson.outcome.name, "unknown-question");
  EXPECT_EQ(nlohmann::json::parse(asJson.out)[0]["kind"], "error");  // asked for JSON, the error is an answer too
}

class TestManualCommand : public Commands {};

TEST_F(TestManualCommand, APageIsPrintedAsTextOrJsonAndAnUnknownTopicListsTheTopics) {
  const Ended page = run({"manual", "grammar"});
  EXPECT_EQ(page.outcome.name, "default");
  EXPECT_FALSE(page.out.empty());
  EXPECT_EQ(page.out.back(), '\n');
  const Ended json = run({"manual", "class", "--json"});
  EXPECT_EQ(json.outcome.name, "default");
  const auto described = nlohmann::json::parse(json.out);
  EXPECT_EQ(described["topic"], "class");
  EXPECT_TRUE(described.contains("kind"));
  EXPECT_EQ(described["text"], run({"manual", "class"}).out);  // the page printed is the page described
  const Ended none = run({"manual", "no-such-topic"});
  EXPECT_EQ(none.outcome.name, "no-topic");
  EXPECT_NE(none.outcome.message.find(" grammar"), std::string::npos);
  EXPECT_EQ(none.out, "");
}

class TestSkillCommand : public Commands {};

// DS-898: print writes the manual's skill page; install writes it as SKILL.md in --dir and says the file; a folder that
// cannot be made is the door's unwritten, and nothing is printed.
TEST_F(TestSkillCommand, PrintWritesTheSkillPageAndInstallWritesItWhereDirSays) {
  const Ended printed = run({"skill", "print"});
  EXPECT_EQ(printed.outcome.name, "default");
  EXPECT_EQ(printed.out.rfind("---\nname: driftspec\n", 0), 0u);
  const auto dir = std::filesystem::path(::testing::TempDir()) / ("ds-898-skill-" + std::to_string(std::random_device{}()));
  const Ended installed = run({"skill", "install", "--dir", dir.string()});
  EXPECT_EQ(installed.outcome.name, "default");
  EXPECT_EQ(installed.out, (dir / "SKILL.md").string() + "\n");
  std::ifstream in(dir / "SKILL.md");
  EXPECT_EQ(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()), printed.out);
  std::ofstream(dir / "a-file") << "not a folder\n";
  const Ended unwritten = run({"skill", "install", "--dir", (dir / "a-file" / "under").string()});
  EXPECT_EQ(unwritten.outcome.name, "unwritten");
  EXPECT_EQ(unwritten.out, "");
  std::error_code left;  // a folder of its own per run, removed after (DS-1156)
  std::filesystem::remove_all(dir, left);
}

/// ds history (DS-1082): its verb, its line in --help, and a workspace that is none ends before git is asked.
TEST(TestHistoryCommand, IsTheHistoryVerbAndRefusesAPathWithNoWorkspace) {
  const drift::ds::model::Metamodel metamodel;
  drift::ds::app::HistoryCommand command(metamodel);
  EXPECT_EQ(command.name(), "history");
  EXPECT_NE(command.summary().find("history"), std::string::npos);
  CLI::App app;
  CLI::App* sub = app.add_subcommand("history");
  command.declare(*sub);
  app.parse("history -f json no/such/workspace", false);  // no slash first: on Windows CLI11 reads that as an option
  EXPECT_EQ(command.run().name, "no-workspace");
}

}  // namespace
