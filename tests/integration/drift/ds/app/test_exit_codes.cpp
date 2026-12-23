// @verifies VER-00228-1
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "drift/ds/app/CommandLine.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// The ds command line run in process over workspaces (DS-409): one parse over every verb, the verb named run on a
/// workspace and its use case, and the outcome or the failure turned into the exit code the manual gives it (DS-79),
/// with what the outcome says on stderr, as ds has always said it.
class ExitCodes : public ::testing::Test {
 protected:
  const std::string hola = std::string(DRIFTSPEC_EXAMPLES_DIR) + "/hola";
  std::filesystem::path root;

  void SetUp() override {
    root = std::filesystem::path(::testing::TempDir()) /
           (std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "-" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(root / "empty");
  }
  // removed whatever a test left unreadable; a folder of its own per run, so none is shared (DS-1156)
  void TearDown() override {
    std::error_code left;
    std::filesystem::remove_all(root, left);
  }

  /// What one command line ends in: its exit code, and what it wrote on stdout and on stderr.
  struct Ran {
    int code;
    std::string out;
    std::string err;
  };

  /// A command line, the program's name first, run as main runs it.
  static Ran run(const std::vector<std::string>& words) {
    ::testing::internal::CaptureStdout();
    ::testing::internal::CaptureStderr();
    const int code = drift::ds::app::CommandLine().run(words);
    const std::string out = ::testing::internal::GetCapturedStdout();
    return {code, out, ::testing::internal::GetCapturedStderr()};
  }

  /// A workspace of one file whose call gives a parameter too many: an error among its findings.
  std::string broken() const {
    const auto dir = root / "broken";
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "broken.ds") << "package p {\n"
                                        "  module m {\n"
                                        "    class Leaf {\n"
                                        "      + work(a: int) -> int\n"
                                        "    }\n"
                                        "    class Root {\n"
                                        "      + run() -> int\n"
                                        "    }\n"
                                        "    sequence Root::run {\n"
                                        "      local leaf: Leaf\n"
                                        "      -> leaf.work(1, 2) -> x\n"
                                        "      return x\n"
                                        "    }\n"
                                        "  }\n"
                                        "}\n";
    return dir.string();
  }
};

class TestExitCodes : public ExitCodes {};

// @verifies VER-00522-1
TEST_F(TestExitCodes, EachCommandThatLoadsAWorkspaceTakesJobsAndRefusesNone) {  // REQ-00522-1
  const std::vector<std::vector<std::string>> commands = {
      {"ds", "check", hola}, {"ds", "export", hola}, {"ds", "query", hola, "diagrams"}, {"ds", "render", hola, "CL_Hola", "-f", "svg"}};
  for (const auto& command : commands) {
    const auto with = [&command](const std::vector<std::string>& jobs) {
      std::vector<std::string> words = command;
      words.insert(words.end(), jobs.begin(), jobs.end());
      return run(words);
    };
    EXPECT_EQ(with({"-j", "2"}).code, 0) << command[1];
    EXPECT_EQ(with({"--jobs", "2"}).code, 0) << command[1];
    EXPECT_NE(with({"-j", "0"}).code, 0) << command[1];
    EXPECT_NE(with({"-j", "0"}).err.find("takes a whole number, 1 or more, not 0"), std::string::npos) << command[1];  // DS-859
  }
}

// @verifies VER-00729-1
TEST_F(TestExitCodes, TheHelpOfACommandThatTakesJobsNamesItsDefaultAndItsBound) {  // REQ-00729-1
  for (const std::string verb : {"check", "export", "render", "query"}) {
    const std::string help = run({"ds", verb, "--help"}).out;
    EXPECT_NE(help.find("--jobs"), std::string::npos) << verb;
    EXPECT_NE(help.find("default 1"), std::string::npos) << verb;
    EXPECT_NE(help.find("at most the machine's hardware threads"), std::string::npos) << verb << help;
  }
}

TEST_F(TestExitCodes, AWordThatIsNoCommandIsSaidWithTheCommands) {  // DS-859
  const Ran ran = run({"ds", "chekc", "."});
  EXPECT_EQ(ran.code, 2);
  EXPECT_EQ(ran.err.rfind("ds: chekc is not a command; the commands are ", 0), 0u) << ran.err;
  EXPECT_NE(ran.err.find("check"), std::string::npos) << ran.err;
}

TEST_F(TestExitCodes, EachOutcomeOfAVerbEndsInItsExitCode) {
  EXPECT_EQ(run({"ds", "check", hola}).code, 0);                                 // default
  EXPECT_EQ(run({"ds", "check", broken()}).code, 1);                             // errors
  EXPECT_EQ(run({"ds", "export", hola}).code, 0);                                // default
  EXPECT_EQ(run({"ds", "render", hola, "CL_Hola", "-f", "svg"}).code, 0);        // default
  EXPECT_EQ(run({"ds", "render", hola, "CL_Hola", "-f", "layout"}).code, 0);     // default, of see-design
  EXPECT_EQ(run({"ds", "query", hola, "diagrams"}).code, 0);                     // default
  EXPECT_EQ(run({"ds", "manual", "grammar"}).code, 0);                           // default
  const Ran missing = run({"ds", "render", hola, "CL_Nowhere", "-f", "cells"});  // no-diagram, of see-design
  EXPECT_EQ(missing.code, 1);
  EXPECT_EQ(missing.err, "no diagram named CL_Nowhere\n");
  EXPECT_EQ(run({"ds", "render", hola, "CL_Nowhere", "-f", "svg"}).code, 1);  // no-diagram, the door's drawing
  const Ran weather = run({"ds", "query", hola, "weather"});                  // unknown-question
  EXPECT_EQ(weather.code, 1);
  EXPECT_EQ(weather.out, "");
  EXPECT_EQ(weather.err.rfind("weather: not a question ds answers\nquestions: diagrams", 0), 0u) << weather.err;
  const Ran topic = run({"ds", "manual", "no-such-topic"});  // no-topic
  EXPECT_EQ(topic.code, 1);
  EXPECT_EQ(topic.err.rfind("no page 'no-such-topic' in the manual; there are:\n  ", 0), 0u) << topic.err;
  const Ran which = run({"ds", "render", hola, "-f", "svg"});  // bad-usage, the door's
  EXPECT_EQ(which.code, 2);
  EXPECT_EQ(which.err, "which diagram? ds query " + hola + " diagrams lists them\n");
}

TEST_F(TestExitCodes, AWrongCommandLineIsBadUsageAndHelpIsNot) {
  EXPECT_EQ(run({"ds"}).code, 2);
  EXPECT_EQ(run({"ds", "no-such-command"}).code, 2);
  EXPECT_EQ(run({"ds", "check"}).code, 2);
  EXPECT_EQ(run({"ds", "render", hola, "-f", "yaml"}).code, 2);
  const Ran help = run({"ds", "render", "--help"});
  EXPECT_EQ(help.code, 0);
  EXPECT_NE(help.out.find("Exit codes:"), std::string::npos);  // every verb says its exit codes, from the manual
  const Ran version = run({"ds", "--version"});
  EXPECT_EQ(version.code, 0);
  EXPECT_EQ(version.out, "ds " + drift::ds::model::Metamodel().version() + "\n");
}

TEST_F(TestExitCodes, APathThatIsNoWorkspaceIsSaidAndEveryVerbExitsTwo) {
  const std::string file = (root / "note.txt").string();
  std::ofstream(file) << "not a design\n";
  const std::string empty = (root / "empty").string();
  for (const std::string verb : {"check", "export", "query"}) {
    std::vector<std::string> words = {"ds", verb, file};
    if (verb == "query") words.push_back("diagrams");
    const Ran ran = run(words);
    EXPECT_EQ(ran.code, 2) << verb;
    EXPECT_EQ(ran.err, "cannot read " + file + ": not a directory\n") << verb;
    words[2] = empty;
    EXPECT_EQ(run(words).err, "no .ds file under " + empty + ": it is not a workspace\n") << verb;
    words[2] = (root / "nothing-here").string();  // a path nothing is at (DS-859)
    EXPECT_EQ(run(words).err, "cannot read " + words[2] + ": it does not exist\n") << verb;
  }
  const std::string missing = (root / "missing").string();
  const Ran nothing = run({"ds", "render", missing, "-f", "svg"});
  EXPECT_EQ(nothing.code, 2);
  EXPECT_EQ(nothing.err, "cannot read " + missing + ": neither a workspace nor a render-IR document\n");
  EXPECT_EQ(run({"ds", "render", empty, "-f", "svg"}).code, 2);
}

TEST_F(TestExitCodes, AFileThatCannotBeReadIsSaidWithTheCodeOfBadInput) {
  const auto dir = root / "unreadable-workspace";
  std::filesystem::create_directories(dir);
  const auto file = dir / "a.ds";
  std::ofstream(file) << "package p {}\n";
  std::filesystem::permissions(file, std::filesystem::perms::none);
  if (std::ifstream(file)) {
    std::filesystem::permissions(file, std::filesystem::perms::owner_all);
    GTEST_SKIP() << "this user reads any file";
  }
  const Ran ran = run({"ds", "check", dir.string()});
  std::filesystem::permissions(file, std::filesystem::perms::owner_all);
  EXPECT_EQ(ran.code, 2);
  EXPECT_EQ(ran.err, "ds: cannot read " + file.string() + "\n");
}

TEST_F(TestExitCodes, AFileThatCannotBeWrittenIsSaidAndExitsOne) {
  const std::string to = (root / "no-such-dir" / "out.svg").string();
  const Ran ran = run({"ds", "render", hola, "CL_Hola", "-f", "svg", "-o", to});
  EXPECT_EQ(ran.code, 1);  // unwritten, the door's
  EXPECT_EQ(ran.err, "cannot write " + to + "\n");
  EXPECT_EQ(ran.out, "");
}

TEST_F(TestExitCodes, ADocumentIsWrittenToTheFileOutputNames) {
  const std::string to = (root / "scene.json").string();
  const Ran ran = run({"ds", "render", hola, "-f", "json", "-o", to});
  EXPECT_EQ(ran.code, 0);
  EXPECT_EQ(ran.out, "");
  std::ifstream in(to, std::ios::binary);
  const std::string written((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  EXPECT_EQ(written, run({"ds", "render", hola, "-f", "json"}).out);
}

// REQ-00763-1: the SVG named each file as the workspace was given, so an absolute path left the machine in it.
// @verifies VER-00763-1
TEST_F(ExitCodes, ADrawingNamesItsFilesFromTheWorkspace) {
  const auto dir = root / "shop";
  std::filesystem::create_directories(dir / "inner");
  std::ofstream(dir / "inner" / "a.ds")
      << "package p {\n  requirement REQ-00001-1: A thing shall be\n  module m {\n"
         "    class A {\n      @requirement REQ-00001-1\n      @requirement REQ-00009-1\n      + go() -> int\n    }\n"
         "    sequence A::go {\n      return 1\n    }\n  }\n}\n"
         "diagram REQ_P {\n  kind: requirement\n  include: p@*\n}\n"
         "diagram SEQ_Go {\n  kind: sequence\n  include: p@m::A::go\n}\n";
  const std::string absolute = std::filesystem::absolute(dir).string();
  const std::string generic = std::filesystem::absolute(dir).generic_string();
  const auto cwd = std::filesystem::current_path();
  std::filesystem::current_path(root);
  for (const std::string diagram : {"REQ_P", "SEQ_Go"})
    for (const std::string format : {"svg", "ir", "layout"}) {
      // not near and far: Windows' headers define both as nothing (DS-915)
      const Ran relative = run({"ds", "render", "shop", diagram, "-f", format});
      const Ran whole = run({"ds", "render", absolute, diagram, "-f", format});
      EXPECT_EQ(relative.code, 0) << diagram << " " << format;
      EXPECT_EQ(relative.out, whole.out) << diagram << " " << format;
      EXPECT_EQ(whole.out.find(absolute), std::string::npos) << diagram << " " << format;
      EXPECT_EQ(whole.out.find(generic), std::string::npos) << diagram << " " << format;  // nor with '/' (DS-917)
      if (format == "svg") EXPECT_NE(relative.out.find("\"inner/a.ds:"), std::string::npos) << diagram << relative.out.substr(0, 400);
    }
  // as given, written with '/' as ds writes every file's name, on Windows too (DS-917)
  EXPECT_NE(run({"ds", "check", absolute}).out.find(generic), std::string::npos) << "a finding still names it as given";
  std::filesystem::current_path(cwd);
}

// DS-778 (REQ-00760-1): each was drawn empty, exit code 0 and no word.
// @verifies VER-00760-1
TEST_F(ExitCodes, AnEmptyDrawingSaysSoAndEndsWell) {
  const auto dir = root / "nothing";
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "a.ds") << "package p {\n  module m {\n    class A { }\n  }\n}\n"
                                 "diagram CL_Full {\n  include: p@m\n}\n"
                                 "diagram CL_None {\n  include: p@gone\n}\n"
                                 "diagram CALLS_None {\n  kind: calls\n  include: p@gone\n}\n"
                                 "diagram TREE_None {\n  kind: calltree\n  include: p@gone\n}\n"
                                 "diagram ST_None {\n  kind: state\n  include: p@gone\n}\n"
                                 "diagram WALK_M {\n  kind: walkthrough\n}\n"
                                 "diagram CL_All {\n  include: p@m\n  exclude: p@m\n}\n"
                                 "diagram CL_Bare {\n  kind: class\n}\n"
                                 "diagram TB_One {\n  kind: table\n  for class c in p\n  column id: c.id\n}\n"
                                 "diagram TB_NoRow {\n  kind: table\n  for class c in p\n  where name(c) = \"none\"\n"
                                 "  column id: c.id\n  column name: c.name\n}\n";
  for (const std::string format : {"svg", "text", "cells", "ir", "layout"}) {
    const auto err = [&](const std::string& diagram) {
      const Ran ran = run({"ds", "render", dir.string(), diagram, "-f", format});
      EXPECT_EQ(ran.code, 0) << diagram << " " << format;
      return ran.err;
    };
    EXPECT_EQ(err("CL_Full"), "") << format;
    // a walkthrough is no single drawing (DS-857): as text its steps, said well; any other drawing points to its page
    const Ran walk = run({"ds", "render", dir.string(), "WALK_M", "-f", format});
    EXPECT_EQ(walk.code, format == "text" ? 0 : 2) << format;
    if (format == "text")
      EXPECT_EQ(walk.err, "") << format;
    else
      EXPECT_NE(walk.err.find("-f html"), std::string::npos) << walk.err;
    for (const std::string none : {"CL_None", "CALLS_None", "TREE_None", "ST_None", "TB_NoRow", "CL_All"})
      EXPECT_NE(err(none).find(none + " is empty: No"), std::string::npos) << none << " " << format;
    EXPECT_EQ(err("TB_One"), "") << "a table of one column is drawn, and says nothing (DS-778) " << format;
  }
  const Ran drawn = run({"ds", "render", dir.string(), "CL_None", "-f", "svg"});
  EXPECT_NE(drawn.out.find("Nothing is left to draw."), std::string::npos) << drawn.out;
  for (const std::string format : {"svg", "text"}) {  // a table of one column is drawn: its heading and its row (DS-778)
    const Ran one = run({"ds", "render", dir.string(), "TB_One", "-f", format});
    EXPECT_NE(one.out.find("p@m::A"), std::string::npos) << format << "\n" << one.out;
    EXPECT_NE(one.out.find("id"), std::string::npos) << format;
  }
}

// REQ-00762-1: a misspelled kind was drawn as classes and no word.
// @verifies VER-00762-1
TEST_F(ExitCodes, AKindThatIsNoneIsSaidAndDrawnAsClasses) {
  const auto dir = root / "kinds";
  std::filesystem::create_directories(dir);
  std::ofstream(dir / "a.ds") << "package p {\n  module m {\n    class A { }\n  }\n}\n"
                                 "diagram X_Kind {\n  kind: clas\n  include: p@m\n}\n"
                                 "diagram CL_Kind {\n  kind: class\n  include: p@m\n}\n";
  for (const std::string format : {"svg", "text", "cells", "ir", "layout"}) {
    const Ran none = run({"ds", "render", dir.string(), "X_Kind", "-f", format});
    EXPECT_EQ(none.code, 0) << format;
    EXPECT_EQ(none.err, "X_Kind: clas is not a kind of diagram; drawn as a class diagram\n") << format;
    EXPECT_EQ(run({"ds", "render", dir.string(), "CL_Kind", "-f", format}).err, "") << format;
  }
  EXPECT_NE(run({"ds", "render", dir.string(), "X_Kind", "-f", "svg"}).out.find(">A<"), std::string::npos);
}

}  // namespace
