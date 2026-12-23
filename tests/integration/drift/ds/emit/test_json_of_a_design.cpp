// @verifies VER-00222-1
#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#include "IrJson.hpp"
#include "drift/core/emit/JsonSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/api/Browser.hpp"
#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/check/Report.hpp"
#include "drift/ds/export/JsonExport.hpp"
#include "drift/ds/format/DescriptionFactory.hpp"
#include "drift/ds/format/FormatFactory.hpp"
#include "drift/ds/model/Identity.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/query/Query.hpp"
#include "drift/ds/render/IrExport.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/scene/Scene.hpp"

namespace {

/// The style the drawings are written in, made once for the file (DS-393).
// built on first use, not when the executable starts: a test reaches the theme only if it uses it (DS-473)
const drift::ds::render::Look& look() {
  static const drift::ds::render::Look built;
  return built;
}
const drift::core::theme::Theme& theme() { return look().theme(); }

/// Every JSON document ds writes, over designs of every size (DS-397): each writer lent a checked sink, and each
/// door that builds its own, writes its fields in byte order and the bytes nlohmann writes for the same document,
/// which is what ds wrote before the sink: parsed and written again by nlohmann, it comes out the same.
class TestJsonOfADesign : public ::testing::Test {
 protected:
  /// A workspace of the repository, as text: ds's own design and the examples.
  struct Loaded {
    std::string name;
    drift::ds::api::Files files;
    std::unique_ptr<drift::ds::api::Workspace> workspace;
  };

  static void SetUpTestSuite() {
    for (const std::string dir : {"design", "examples/hola", "examples/shop", "examples/states"}) {
      Loaded loaded{dir, {}, nullptr};
      drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
      for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_SOURCE_DIR) + "/" + dir)) loaded.files[f.path] = f.text;
      loaded.workspace = std::make_unique<drift::ds::api::Workspace>(drift::ds::api::Workspace::madeFor(metamodel(), loaded.files));
      workspaces().push_back(std::move(loaded));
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

  /// The document reads back as nlohmann writes it: compact, or indented by two.
  static void asNlohmannWrites(const std::string& written, bool pretty, const std::string& what) {
    nlohmann::json tree;
    ASSERT_NO_THROW(tree = nlohmann::json::parse(written)) << what;
    EXPECT_EQ(pretty ? tree.dump(2) : tree.dump(), written) << what;
  }
};

TEST_F(TestJsonOfADesign, EveryWriterLentACheckedSinkWritesWhatNlohmannWrote) {
  for (const Loaded& loaded : workspaces()) {
    const drift::ds::model::Model& model = loaded.workspace->model();
    const drift::ds::exporter::JsonExport exporter(metamodel());
    for (bool pretty : {false, true}) {
      drift::core::emit::JsonSink sink(pretty, true);
      exporter.render(model, sink);
      asNlohmannWrites(sink.result(), pretty, loaded.name + " export");
      const drift::core::scene::SceneDocument scene = drift::ds::scene::Scene(model, metamodel()).build();
      drift::ds::format::DescriptionFactory::scene(scene)->describe(sink);
      asNlohmannWrites(sink.result(), pretty, loaded.name + " scene");
      const drift::ds::check::Report report = drift::ds::check::Report::of(model, metamodel());
      drift::ds::format::DescriptionFactory::report(report)->describe(sink);
      asNlohmannWrites(sink.result(), pretty, loaded.name + " report");
    }
    drift::core::emit::JsonSink sink(false, true);
    int written = 0;
    for (const auto& e : model.entities()) {
      if (++written > 300) break;  // enough of every kind, in the order of identities; the export above holds them all
      exporter.entity(e.second, model, sink);
      asNlohmannWrites(sink.result(), false, e.first);
      exporter.relations(model.index().touching(e.first), sink);
      asNlohmannWrites(sink.result(), false, e.first + " touching");
    }
    for (const auto& q : drift::ds::query::Query::questions()) {
      const auto answers = drift::ds::query::Query(model, metamodel()).ask(q.name, "");
      drift::ds::format::DescriptionFactory::answers(answers)->describe(sink);
      asNlohmannWrites(sink.result(), false, loaded.name + " " + q.name);
    }
    const drift::ds::render::IrExport ir(model, metamodel());
    for (const auto& id : ir.diagrams()) {
      if (drift::ds::test::irJson(ir, id).size() > 64 * 1024)
        continue;  // a large drawing lays out slowly in a debug build; the goldens hold one
      const drift::core::render::IrDocument diagram = *ir.document(id);
      for (const char* format : {"layout", "cells"}) {
        (std::string(format) == "layout" ? drift::ds::format::DescriptionFactory::layout(diagram, look(), 0)
                                         : drift::ds::format::DescriptionFactory::cells(diagram, look(), 0))
            ->describe(sink);
        const std::string drawn = sink.result();
        ASSERT_FALSE(drawn.empty());
        asNlohmannWrites(drawn, false, id + " " + format);
      }
    }
    drift::core::format::FormatOptions options;
    options.focus = {"no::such", "a \"quoted\" </script> name"};
    EXPECT_NE(drift::ds::format::FormatFactory::scene()
                  .at("html")
                  ->write(drift::ds::scene::Scene(model, metamodel()).build(), options, sink)
                  .find("<html"),
              std::string::npos);
  }
}

TEST_F(TestJsonOfADesign, EveryAnswerOfTheDoorsReadsBackAsNlohmannWritesIt) {
  for (const Loaded& loaded : workspaces()) {
    const drift::ds::api::Workspace& ws = *loaded.workspace;
    asNlohmannWrites(ws.exportModel(), false, loaded.name + " export");
    asNlohmannWrites(ws.report(), false, loaded.name + " report");
    asNlohmannWrites(drift::ds::api::Api(metamodel()).report(ws.model(), true), true, loaded.name + " report, indented");
    EXPECT_EQ(ws.find("no@such::thing"), "null");
    int asked = 0;
    for (const auto& e : ws.model().entities()) {
      if (++asked > 300) break;  // enough of every kind, in the order of identities
      const std::string& id = e.first;
      for (const std::string& answer :
           {ws.find(id), ws.from(id), ws.to(id), ws.touching(id), ws.members(id), ws.parent(id), ws.children(id), ws.revisionOf(id)})
        asNlohmannWrites(answer, false, id);
      if (e.second.kind == drift::ds::model::Kind::Sequence) {
        asNlohmannWrites(ws.tree(id), false, id + " tree");
        asNlohmannWrites(ws.steps(id, "*"), false, id + " steps");
        asNlohmannWrites(ws.walk(id, "", 3), false, id + " walk");
      }
      if (e.second.kind == drift::ds::model::Kind::Diagram) {
        const std::string name = drift::ds::model::Identity(id).diagramName();
        asNlohmannWrites(ws.shows(name), false, id + " shows");
        if (e.second.field("kind") == "walkthrough") continue;  // no single drawing: its steps, or its page (DS-857)
        for (const char* format : {"layout", "cells"}) {
          std::string drawn = ws.render(name, format, 0);
          if (drawn.empty()) continue;
          drawn.pop_back();
          asNlohmannWrites(drawn, false, id + " " + format);
        }
      }
    }
    for (const auto& q : drift::ds::query::Query::questions()) asNlohmannWrites(ws.ask(q.name, ""), false, loaded.name + " " + q.name);
    nlohmann::json request{{"files", loaded.files}, {"width", 0}};
    const std::string answer = drift::ds::api::Browser(metamodel()).answer(request.dump());
    EXPECT_EQ(answer.find("{\"error\""), std::string::npos) << answer.substr(0, 200);
    asNlohmannWrites(answer, false, loaded.name + " browser");
  }
  const drift::ds::api::Browser browser(metamodel());
  for (const char* topic : {"", "class", "E-RULE-BROKEN", "commands", "no such topic"})
    asNlohmannWrites(browser.answer(nlohmann::json{{"manual", topic}}.dump()), false, std::string("manual ") + topic);
  asNlohmannWrites(browser.answer("not json"), false, "an error");
  asNlohmannWrites(drift::ds::api::Api::expectedAt("package p {\n  \n}\n", 1, 2), false, "expected");
}

TEST_F(TestJsonOfADesign, AWriteThatFailsHalfWayWritesNothingOfTheDocument) {
  // ds's whole design, and one file whose path is not UTF-8: its entity is written near the end of the export, after
  // megabytes of it, and the sink refuses the path there. The door gives nothing of the document: it raises.
  drift::ds::api::Files files = workspaces().front().files;
  files["z\xe9.ds"] = "package zz {\n}\n";
  const drift::ds::api::Workspace ws = drift::ds::api::Workspace::madeFor(metamodel(), files);
  EXPECT_THROW((void)ws.exportModel(), std::runtime_error);
  EXPECT_THROW((void)ws.find("zz"), std::runtime_error);
  asNlohmannWrites(ws.find(workspaces().front().workspace->model().entities().begin()->first), false, "a sound entity");
  // the same document written into a sink: the sink holds what was written before the refusal, and nobody takes it
  drift::core::emit::JsonSink sink(true, true);
  EXPECT_THROW(drift::ds::exporter::JsonExport(metamodel()).render(ws.model(), sink), std::runtime_error);
}

}  // namespace
