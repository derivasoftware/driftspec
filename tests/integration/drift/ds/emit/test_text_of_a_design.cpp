// @verifies VER-00227-1
#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/scene/Scene.hpp"
#include "drift/ds/service/UseCases.hpp"

/// Every document ds writes as text, over designs of every size (DS-399): the report and the answers described once
/// and written by the text sink are what ds check and ds query printed before, when each had a writer of its own,
/// which lives on here as what the text is compared with; every other document handed to the text sink fails
/// NotImplemented, naming it; and the JSON sink writes none of the presentation the descriptions say.
class TestTextOfADesign : public ::testing::Test {
 protected:
  /// A workspace of the repository: ds's own design and the examples.
  struct Loaded {
    std::string name;
    std::unique_ptr<drift::ds::api::Workspace> workspace;
  };

  static void SetUpTestSuite() {
    for (const std::string dir :
         {"design", "examples/hola", "examples/shop", "examples/states", "tests/corpus/diag", "tests/corpus/failures"}) {
      drift::ds::api::Files files;
      drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
      for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/" + dir)) files[f.path] = f.text;
      if (files.empty()) continue;
      workspaces().push_back({dir, std::make_unique<drift::ds::api::Workspace>(drift::ds::api::Workspace::madeFor(metamodel(), files))});
    }
  }
  static void TearDownTestSuite() { workspaces().clear(); }
  static const drift::ds::model::Metamodel& metamodel() {
    static const drift::ds::model::Metamodel m;
    return m;
  }
  static std::vector<Loaded>& workspaces() {
    static std::vector<Loaded> all;
    return all;
  }
  static const drift::ds::render::Look& look() {
    static const drift::ds::render::Look t;
    return t;
  }
  static const drift::core::theme::Theme& theme() { return look().theme(); }

  /// What ds check printed before the text sink (ReportText, DS-431, DS-435).
  static std::string printedReport(const drift::ds::check::Report& report, const std::string& workspace) {
    std::string out;
    for (const auto& f : report.findings)
      out += f.location.file + ":" + std::to_string(f.location.line) + ":" + std::to_string(f.location.column) + "  " + f.code + "  " +
             f.message + "\n";
    const std::size_t open = report.coverage.size();
    out += counted(report.entities, "entity", "entities") + " · " + std::to_string(report.expected) + " expected · " +
           counted(report.relations, "relation", "relations") + " · " + counted(report.findings.size(), "finding", "findings") +
           (open ? " · " + std::to_string(open) + " open" : "") + "\n";
    if (open)
      out += std::to_string(open) + (open == 1 ? " open item" : " open items") + " of coverage: ds query " +
             (workspace.empty() ? "<workspace>" : workspace) + " coverage lists them\n";
    return out;
  }
  static std::string counted(std::size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

  /// What ds query printed before the text sink (AnswersText).
  static std::string printedAnswers(const std::vector<drift::ds::query::Answer>& answers) {
    std::string out;
    for (const auto& a : answers) out += a.kind + "  " + a.id + (a.detail.empty() ? "" : "  " + a.detail) + "\n";
    return out;
  }

  /// The document written by the text sink, found by its name.
  static std::string asText(const drift::core::format::ADescription& description) {
    const auto sink = drift::core::emit::SinkFactory::of("text", false);
    description.describe(*sink);
    return sink->result();
  }
};

TEST_F(TestTextOfADesign, TheReportOfEveryDesignAsTextIsWhatDsCheckPrinted) {
  ASSERT_GE(workspaces().size(), 4u);
  bool open = false, found = false;
  for (const Loaded& loaded : workspaces()) {
    const drift::ds::check::Report report = drift::ds::check::Report::of(loaded.workspace->model(), metamodel());
    open = open || !report.coverage.empty();
    found = found || !report.findings.empty();
    for (const std::string& workspace : {loaded.name, std::string()})
      EXPECT_EQ(asText(*drift::ds::format::DescriptionFactory::report(report, workspace)), printedReport(report, workspace)) << loaded.name;
  }
  EXPECT_TRUE(open);   // a design with open coverage, which says where it is listed
  EXPECT_TRUE(found);  // and one with findings, a line each
}

TEST_F(TestTextOfADesign, TheAnswersOfEveryQuestionAsTextAreWhatDsQueryPrinted) {
  for (const Loaded& loaded : workspaces()) {
    const drift::ds::query::Query query(loaded.workspace->model(), metamodel());
    std::vector<std::string> subjects{""};
    int taken = 0;
    for (const auto& e : loaded.workspace->model().entities()) {
      if (++taken > 40) break;  // a spread of identities, for the questions about one entity
      subjects.push_back(e.first);
    }
    for (const auto& q : drift::ds::query::Query::questions())
      for (const auto& subject : subjects) {
        const auto answers = query.ask(q.name, subject);
        if (!answers.empty() && answers.front().kind == "error") continue;  // said on stderr by the command line, never as text
        EXPECT_EQ(asText(*drift::ds::format::DescriptionFactory::answers(answers)), printedAnswers(answers)) << q.name << " " << subject;
      }
  }
  EXPECT_EQ(asText(*drift::ds::format::DescriptionFactory::answers({})), "");  // no answers: nothing, as ds query printed
}

TEST_F(TestTextOfADesign, EveryOtherDocumentOfADesignHandedToTheTextSinkFailsNamingIt) {
  const Loaded& loaded = workspaces().front();
  const drift::core::scene::SceneDocument scene = drift::ds::scene::Scene(loaded.workspace->model(), metamodel()).build();
  const drift::ds::render::IrExport ir(loaded.workspace->model(), metamodel());
  ASSERT_FALSE(ir.diagrams().empty());
  const drift::core::render::IrDocument diagram = *ir.document(ir.diagrams().front());  // the IR as a document (DS-458)
  std::vector<std::unique_ptr<drift::core::format::ADescription>> others;
  others.push_back(drift::ds::format::DescriptionFactory::scene(scene));
  others.push_back(drift::ds::format::DescriptionFactory::layout(diagram, look(), 0));
  others.push_back(drift::ds::format::DescriptionFactory::cells(diagram, look(), 0));
  for (const auto& description : others) {
    try {
      (void)asText(*description);
      FAIL() << "the " << description->name() << " was handed over as text it says nothing of";
    } catch (const drift::core::emit::NotImplemented& e) {
      EXPECT_EQ(e.document(), description->name());
      EXPECT_EQ(e.technology(), "text");
      EXPECT_EQ(std::string(e.what()), "the " + description->name() + " is not written in text");
    }
  }
}

TEST_F(TestTextOfADesign, TheJsonSinkSkipsThePresentationOfEveryDocument) {
  // the report and the answers say their presentation too; the JSON written is what the engine's doors answer
  for (const Loaded& loaded : workspaces()) {
    const drift::ds::api::Workspace& ws = *loaded.workspace;
    const drift::ds::check::Report report = drift::ds::check::Report::of(ws.model(), metamodel());
    for (bool pretty : {false, true}) {
      const auto sink = drift::core::emit::SinkFactory::of("json", pretty);
      drift::ds::format::DescriptionFactory::report(report, loaded.name)->describe(*sink);
      const std::string written = sink->result();
      EXPECT_EQ(written, drift::ds::api::Api(metamodel()).report(ws.model(), pretty)) << loaded.name;
      EXPECT_EQ(written.find(" entities · "), std::string::npos) << loaded.name;  // the counts said as prose: not in it
      EXPECT_EQ(written.find("coverage lists them"), std::string::npos) << loaded.name;
    }
    const auto answers = drift::ds::query::Query(ws.model(), metamodel()).ask("entities", "");
    const auto sink = drift::core::emit::SinkFactory::of("json", false);
    drift::ds::format::DescriptionFactory::answers(answers)->describe(*sink);
    const std::string written = sink->result();
    EXPECT_EQ(written, ws.ask("entities", "")) << loaded.name;
    if (!answers.empty()) EXPECT_EQ(written.find(answers.front().kind + "  " + answers.front().id), std::string::npos);  // no row
  }
}

/// A drawing reaches the sink as a verbatim text (DS-474): every diagram of every design, drawn by see-design in svg and
/// in text, is written by the text sink exactly as render draws it, once per document, a second one refused; the JSON
/// sink says it cannot write it, rather than skip it.
// @verifies VER-00320-1
TEST_F(TestTextOfADesign, EveryDrawingOfADesignIsWrittenAsItIsByTheTextSinkAndRefusedByTheJsonSink) {
  std::size_t drawn = 0;
  const drift::ds::service::SeeDesign see(metamodel());
  for (const Loaded& loaded : workspaces()) {
    const drift::ds::model::Model& model = loaded.workspace->model();
    const drift::ds::render::IrExport ir(model, metamodel());
    for (const auto& id : ir.diagrams()) {
      const std::string name = id.substr(id.find("diagram:") + 8);   // ...diagram:NAME
      if (model.find(id)->field("kind") == "walkthrough") continue;  // no single drawing: its steps, or its page (DS-857)
      const drift::core::render::IrDocument diagram = *ir.document(id);
      for (const std::string format : {"svg", "text"}) {
        const auto text = drift::core::emit::SinkFactory::text();
        ASSERT_EQ(see.run(model, {{{"format", format}, {"diagram", name}}}, *text).name, "default") << loaded.name << " " << name;
        const std::string expected = format == "svg" ? drift::core::render::Svg(theme(), look().notation()).render(diagram, 0)
                                                     : drift::core::render::Text(theme(), look().notation()).render(diagram, false, 0);
        EXPECT_THROW(text->verbatim("again"), std::logic_error) << name;  // the drawing is the whole document
        EXPECT_EQ(text->result(), expected) << loaded.name << " " << name << " " << format;
        const auto json = drift::core::emit::SinkFactory::json(false);
        EXPECT_THROW(see.run(model, {{{"format", format}, {"diagram", name}}}, *json), drift::core::emit::NotImplemented) << name;
        ++drawn;
      }
    }
  }
  EXPECT_GT(drawn, 100u);
}
