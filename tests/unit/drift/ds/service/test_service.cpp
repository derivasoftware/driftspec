#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "drift/core/emit/NotImplemented.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/emit/TextSink.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/core/render/Svg.hpp"
#include "drift/core/render/Text.hpp"
#include "drift/core/theme/Theme.hpp"
#include "drift/ds/api/Api.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/Look.hpp"
#include "drift/ds/service/UseCases.hpp"

namespace {

using drift::ds::service::Request;

/// A workspace of one class and one class diagram, loaded as the engine loads texts (DS-407).
const char* const kDesign =
    "package p {\n"
    "  module m {\n"
    "    class C {\n"
    "      + n: int\n"
    "    }\n"
    "  }\n"
    "}\n\n"
    "diagram CL_P {\n"
    "  kind: class\n"
    "  include: p@m::*\n"
    "}\n\n"
    "diagram CL_R {\n"
    "  kind: class\n"
    "  include: p@m::*\n"
    "  show: rules\n"
    "}\n";

/// A sink that writes into another and says whether anything was written (DS-462): a use case that ends in an outcome
/// such as no-diagram writes nothing, since an outcome is returned, not written, and nothing written has no result.
class Counted : public drift::core::emit::ISink {
 public:
  explicit Counted(drift::core::emit::ISink& to) : to_(to) {}
  bool written() const { return written_; }
  drift::core::emit::ISink& beginRecord() override { return mark(to_.beginRecord()); }
  drift::core::emit::ISink& endRecord() override { return mark(to_.endRecord()); }
  drift::core::emit::ISink& field(std::string_view name) override { return mark(to_.field(name)); }
  drift::core::emit::ISink& beginList() override { return mark(to_.beginList()); }
  drift::core::emit::ISink& endList() override { return mark(to_.endList()); }
  drift::core::emit::ISink& value(std::string_view text) override { return mark(to_.value(text)); }
  drift::core::emit::ISink& integer(std::int64_t value) override { return mark(to_.integer(value)); }
  drift::core::emit::ISink& number(double value) override { return mark(to_.number(value)); }
  drift::core::emit::ISink& boolean(bool value) override { return mark(to_.boolean(value)); }
  drift::core::emit::ISink& null() override { return mark(to_.null()); }
  drift::core::emit::ISink& paragraph(std::string_view text) override { return mark(to_.paragraph(text)); }
  drift::core::emit::ISink& table(const std::vector<std::string_view>& columns) override { return mark(to_.table(columns)); }
  drift::core::emit::ISink& row(const std::vector<std::string_view>& cells) override { return mark(to_.row(cells)); }
  drift::core::emit::ISink& endTable() override { return mark(to_.endTable()); }
  drift::core::emit::ISink& verbatim(std::string_view text) override { return mark(to_.verbatim(text)); }
  /// The end of a description writes nothing: the sink it writes into says whether it accepted any of it (DS-399).
  drift::core::emit::ISink& described(std::string_view document) override {
    to_.described(document);
    return *this;
  }
  std::string result() override { return to_.result(); }

 private:
  drift::core::emit::ISink& mark(drift::core::emit::ISink&) {
    written_ = true;
    return *this;
  }
  drift::core::emit::ISink& to_;
  bool written_ = false;
};

class Fixture : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model = load();

  drift::ds::model::Model load() const {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    return drift::ds::api::Api(metamodel).load({parser.parseText("p.ds", kDesign)});
  }

  /// What a use case describes into a compact JSON sink ("" when it wrote nothing), and how it ended.
  std::pair<std::string, std::string> run(const drift::ds::service::IUseCase& use, const Request& request) const {
    const auto sink = drift::core::emit::SinkFactory::json(false);
    Counted counted(*sink);
    const drift::ds::service::Outcome outcome = use.run(model, request, counted);
    return {counted.written() ? sink->result() : std::string(), outcome.name};
  }
};

class TestRequest : public Fixture {};
class TestBadRequest : public Fixture {};
class TestUseCaseFactory : public Fixture {};
class TestCheckDesign : public Fixture {};
class TestSeeDesign : public Fixture {};
class TestAskModel : public Fixture {};
class TestHandModel : public Fixture {};
class TestLearnLanguage : public Fixture {};
class TestEditDesign : public Fixture {};
class TestPlayDesign : public Fixture {};

TEST_F(TestRequest, AnArgumentIsReadByItsNameAndAMissingOneIsABadRequestOrItsFallback) {
  const Request request{{{"question", "diagrams"}}};
  EXPECT_EQ(request.get("question"), "diagrams");
  EXPECT_EQ(request.getOr("subject", "none"), "none");
  EXPECT_THROW(request.get("subject"), drift::ds::service::BadRequest);
}

TEST_F(TestRequest, ANumberAFlagAndLinesAreReadByTheirName) {
  const Request request{{{"width", "60"}, {"wide", "sixty"}, {"color", "true"}, {"embed", "yes"}, {"focus", "p@m::C\n\np@m::D"}}};
  EXPECT_EQ(request.number("width", "0"), 60);
  EXPECT_EQ(request.number("height", "640"), 640);  // not given: its fallback
  EXPECT_THROW(request.number("wide", "0"), drift::ds::service::BadRequest);
  EXPECT_TRUE(request.flag("color"));
  EXPECT_FALSE(request.flag("embed"));  // only "true" is true
  EXPECT_FALSE(request.flag("whole"));  // not given
  EXPECT_EQ(request.lines("focus"), (std::vector<std::string>{"p@m::C", "", "p@m::D"}));
  const Request ended{{{"focus", "a\nb\n"}}}, empty{{{"focus", "\n"}}};
  EXPECT_EQ(ended.lines("focus"), (std::vector<std::string>{"a", "b"}));  // each item ended by a line break
  EXPECT_EQ(empty.lines("focus"), (std::vector<std::string>{""}));        // one empty item
  EXPECT_TRUE(request.lines("none").empty());
}

TEST_F(TestBadRequest, ABadRequestIsAnInvalidArgumentThatSaysWhatIsMissing) {
  try {
    Request{}.get("diagram");
    FAIL();
  } catch (const std::invalid_argument& e) {
    EXPECT_NE(std::string(e.what()).find("diagram"), std::string::npos);
  }
}

TEST_F(TestUseCaseFactory, ItMakesEachUseCaseByItsNameAndNoOther) {
  for (const auto& name : drift::ds::service::UseCaseFactory::names())
    EXPECT_EQ(drift::ds::service::UseCaseFactory(metamodel).of(name)->name(), name);
  EXPECT_THROW(drift::ds::service::UseCaseFactory(metamodel).of("teleport"), drift::core::emit::NotImplemented);
}

TEST_F(TestCheckDesign, AWorkspaceThatChecksCleanEndsInDefaultWithItsReport) {
  const drift::ds::service::CheckDesign check(metamodel);
  EXPECT_EQ(check.report(model).errors, 0);
  const auto [json, end] = run(check, {});
  EXPECT_EQ(end, "default");
  EXPECT_NE(json.find("\"findings\""), std::string::npos);
}

TEST_F(TestSeeDesign, ADiagramIsDrawnAsItsLayoutAndOneTheWorkspaceLacksIsNoDiagram) {
  const drift::ds::service::SeeDesign see(metamodel);
  EXPECT_TRUE(see.diagram(model, "CL_P").has_value());
  EXPECT_EQ(run(see, {{{"format", "layout"}, {"diagram", "CL_P"}}}).second, "default");
  EXPECT_EQ(run(see, {{{"format", "layout"}, {"diagram", "CL_Nope"}}}), (std::pair<std::string, std::string>{"", "no-diagram"}));
  EXPECT_THROW(run(see, {{{"format", "svg"}, {"diagram", "CL_P"}}}),
               drift::core::emit::NotImplemented);  // no JSON: its sink says so (DS-474)
  EXPECT_FALSE(see.needs(model, {{{"format", "layout"}, {"diagram", "CL_P"}}}).has(drift::ds::check::Step::Rules));  // a class diagram
  EXPECT_TRUE(see.needs(model, {{{"format", "json"}}}).has(drift::ds::check::Step::Rules));  // the viewer reads every step
}

TEST_F(TestSeeDesign, AClassDiagramThatShowsRulesAsksTheCheckForThem) {
  const drift::ds::service::SeeDesign see(metamodel);
  EXPECT_TRUE(see.needs(model, {{{"format", "svg"}, {"diagram", "CL_R"}}}).has(drift::ds::check::Step::Rules));  // DS-1023
}

TEST_F(TestAskModel, AQuestionIsAnsweredAndOneTheModelDoesNotAnswerIsAnUnknownQuestion) {
  const drift::ds::service::AskModel ask(metamodel);
  EXPECT_FALSE(ask.ask(model, "diagrams", "").empty());
  EXPECT_EQ(run(ask, {{{"question", "diagrams"}}}).second, "default");
  EXPECT_EQ(run(ask, {{{"question", "weather"}}}).second, "unknown-question");
  EXPECT_THROW(run(ask, {}), drift::ds::service::BadRequest);
}

/// A question that reads no findings asks only the steps a drawing asks for; one that reads them, every step (DS-932).
TEST_F(TestAskModel, AQuestionThatReadsNoFindingsAsksOnlyTheStepsADrawingAsksFor) {
  const drift::ds::service::AskModel ask(metamodel);
  for (const char* q : {"coupling", "diagrams", "entities", "names", "relations", "shows", "walkthroughs"}) {
    const auto steps = ask.needs(model, {{{"question", q}}});
    EXPECT_TRUE(steps.has(drift::ds::check::Step::Linker)) << q;
    EXPECT_FALSE(steps.has(drift::ds::check::Step::Rules)) << q;
  }
  for (const char* q : {"findings", "coverage", "failures", "artefacts", "behaviours", "weather"})
    EXPECT_TRUE(ask.needs(model, {{{"question", q}}}).has(drift::ds::check::Step::Rules)) << q;
}

TEST_F(TestHandModel, TheModelIsDescribedWhole) {
  const drift::ds::service::HandModel hand(metamodel);
  const auto [json, end] = run(hand, {});
  EXPECT_EQ(end, "default");
  EXPECT_NE(json.find("p@m::C"), std::string::npos);
}

TEST_F(TestLearnLanguage, APageIsDescribedAndOneTheManualLacksIsNoTopic) {
  const drift::ds::service::LearnLanguage learn(metamodel);
  EXPECT_FALSE(learn.page("").empty());
  EXPECT_EQ(run(learn, {}).second, "default");
  EXPECT_EQ(run(learn, {{{"topic", "no-such-topic"}}}), (std::pair<std::string, std::string>{"", "no-topic"}));
  EXPECT_FALSE(learn.needs(model, {}).has(drift::ds::check::Step::Linker));  // it reads no design
}

// a topic in other capitals is named; an unknown one lists the topics a line at a time (DS-855)
TEST_F(TestLearnLanguage, ATopicInOtherCapitalsIsNamedAndTheTopicsComeInShortLines) {
  const drift::ds::service::LearnLanguage learn(metamodel);
  const auto sink = drift::core::emit::SinkFactory::json(false);
  EXPECT_EQ(learn.run(model, {{{"topic", "e-syntax"}}}, *sink).message, "no page 'e-syntax' in the manual: did you mean E-SYNTAX?");
  const std::string listed = learn.run(model, {{{"topic", "weather"}}}, *sink).message;
  EXPECT_NE(listed.find("E-SYNTAX"), std::string::npos);
  std::size_t longest = 0, from = 0;
  for (std::size_t at = listed.find('\n'); at != std::string::npos; from = at + 1, at = listed.find('\n', from))
    longest = std::max(longest, at - from);
  EXPECT_LE(std::max(longest, listed.size() - from), 120U);
}

// a topic one letter off is named too, with the spelling the rest of ds uses (the Owner on !573, DS-855)
TEST_F(TestLearnLanguage, ATopicOneLetterOffIsNamed) {
  const drift::ds::service::LearnLanguage learn(metamodel);
  const auto sink = drift::core::emit::SinkFactory::json(false);
  EXPECT_EQ(learn.run(model, {{{"topic", "comands"}}}, *sink).message, "no page 'comands' in the manual: did you mean commands?");
  EXPECT_EQ(learn.run(model, {{{"topic", "Comands"}}}, *sink).message, "no page 'Comands' in the manual: did you mean commands?");
}

TEST_F(TestEditDesign, TheWordsThatMayComeAtAPlaceAreDescribedAndALineThatIsNoNumberIsABadRequest) {
  const drift::ds::service::EditDesign edit;
  EXPECT_FALSE(edit.expectedAt("package p {\n}\n", 1, 0).empty());
  EXPECT_EQ(run(edit, {{{"text", "package p {\n}\n"}, {"line", "1"}, {"column", "0"}}}).second, "default");
  EXPECT_THROW(run(edit, {{{"text", ""}, {"line", "one"}, {"column", "0"}}}), drift::ds::service::BadRequest);
}

/// A drawing is see-design's (DS-474): drawn through render as it draws, and handed to the sink lent as one verbatim text,
/// so a door draws nothing; the text sink writes it as it is.
TEST_F(TestSeeDesign, ADrawingIsHandedToTheSinkAsOneVerbatimTextAsRenderDrawsIt) {
  const drift::ds::service::SeeDesign see(metamodel);
  const drift::ds::render::Look look;
  const drift::core::theme::Theme& theme = look.theme();
  const drift::core::render::IrDocument ir = *see.diagram(model, "CL_P");
  drift::core::emit::TextSink sink;
  EXPECT_EQ(see.run(model, {{{"format", "svg"}, {"diagram", "CL_P"}, {"width", "300"}}}, sink).name, "default");
  EXPECT_EQ(sink.result(), drift::core::render::Svg(theme, look.notation()).render(ir, 300));
  for (const bool color : {false, true}) {
    EXPECT_EQ(see.run(model, {{{"format", "text"}, {"diagram", "CL_P"}, {"color", color ? "true" : "false"}}}, sink).name, "default");
    EXPECT_EQ(sink.result(), drift::core::render::Text(theme, look.notation()).render(ir, color, 0)) << color;
  }
  // one verbatim text a document: the sink refuses a second, so a drawing is never two
  EXPECT_EQ(see.run(model, {{{"format", "text"}, {"diagram", "CL_P"}}}, sink).name, "default");
  EXPECT_THROW(see.run(model, {{{"format", "text"}, {"diagram", "CL_P"}}}, sink), std::logic_error);
  sink.result();
  // the IR is described, as the structure it is: the text sink writes nothing of it
  EXPECT_THROW(see.run(model, {{{"format", "ir"}, {"diagram", "CL_P"}}}, sink), drift::core::emit::NotImplemented);
  EXPECT_EQ(run(see, {{{"format", "text"}, {"diagram", "CL_Nope"}}}), (std::pair<std::string, std::string>{"", "no-diagram"}));
  EXPECT_THROW(run(see, {{{"format", "svg"}, {"diagram", "CL_P"}, {"width", "wide"}}}), drift::ds::service::BadRequest);
}

TEST_F(TestSeeDesign, ThePageIsFramedOnWhatTheDiagramShowsAndOneTheWorkspaceLacksIsNoDiagram) {
  const drift::ds::service::SeeDesign see(metamodel);
  drift::core::emit::TextSink sink;
  EXPECT_EQ(see.run(model, {{{"format", "html"}, {"title", "the <p> design"}, {"diagram", "CL_P"}}}, sink).name, "default");
  const std::string page = sink.result();
  EXPECT_NE(page.find("<html"), std::string::npos);
  EXPECT_NE(page.find("the &lt;p&gt; design"), std::string::npos);
  EXPECT_NE(page.find("const FOCUS=[\"p@m\",\"p@m::C\"]"), std::string::npos);  // what CL_P shows
  EXPECT_EQ(see.run(model, {{{"format", "html"}, {"title", "p"}, {"focus", "p@m::C\np\n"}}}, sink).name, "default");
  EXPECT_NE(sink.result().find("const FOCUS=[\"p@m::C\",\"p\"]"), std::string::npos);  // the identities given, one a line
  EXPECT_EQ(see.run(model, {{{"format", "html"}, {"title", "p"}, {"embed", "true"}, {"height", "300"}}}, sink).name, "default");
  const std::string frame = sink.result();
  EXPECT_EQ(frame.rfind("<iframe", 0), 0u);
  EXPECT_NE(frame.find("height:300px"), std::string::npos);
  const auto [written, end] = run(see, {{{"format", "html"}, {"diagram", "CL_Nope"}}});
  EXPECT_EQ(end, "no-diagram");
  EXPECT_EQ(written, "");
  EXPECT_TRUE(see.needs(model, {{{"format", "html"}}}).has(drift::ds::check::Step::Rules));  // the viewer reads every step
}

TEST_F(TestSeeDesign, AFormatItDoesNotWriteIsNotImplemented) {
  const drift::ds::service::SeeDesign see(metamodel);
  try {
    run(see, {{{"format", "yaml"}, {"diagram", "CL_P"}}});
    FAIL() << "a format see-design does not write was written";
  } catch (const drift::core::emit::NotImplemented& e) {
    EXPECT_EQ(e.document(), "diagram");
    EXPECT_EQ(e.technology(), "yaml");
    EXPECT_EQ(std::string(e.what()), "the diagram is not written in yaml; there is: cells csv html ir json layout md report svg text");
  }
}

/// A sink that builds what it is given elsewhere and has no text to give back, as a Python sink builds objects (DS-459):
/// its result() is empty. What was written through it is taken from where it went.
class NoText : public drift::core::emit::ISink {
 public:
  drift::core::emit::ISink& beginRecord() override { return keep(to_.beginRecord()); }
  drift::core::emit::ISink& endRecord() override { return keep(to_.endRecord()); }
  drift::core::emit::ISink& field(std::string_view name) override { return keep(to_.field(name)); }
  drift::core::emit::ISink& beginList() override { return keep(to_.beginList()); }
  drift::core::emit::ISink& endList() override { return keep(to_.endList()); }
  drift::core::emit::ISink& value(std::string_view text) override { return keep(to_.value(text)); }
  drift::core::emit::ISink& integer(std::int64_t value) override { return keep(to_.integer(value)); }
  drift::core::emit::ISink& number(double value) override { return keep(to_.number(value)); }
  drift::core::emit::ISink& boolean(bool value) override { return keep(to_.boolean(value)); }
  drift::core::emit::ISink& null() override { return keep(to_.null()); }
  drift::core::emit::ISink& paragraph(std::string_view text) override { return keep(to_.paragraph(text)); }
  drift::core::emit::ISink& table(const std::vector<std::string_view>& columns) override { return keep(to_.table(columns)); }
  drift::core::emit::ISink& row(const std::vector<std::string_view>& cells) override { return keep(to_.row(cells)); }
  drift::core::emit::ISink& endTable() override { return keep(to_.endTable()); }
  drift::core::emit::ISink& verbatim(std::string_view text) override { return keep(to_.verbatim(text)); }
  drift::core::emit::ISink& described(std::string_view document) override {
    to_.described(document);
    return *this;
  }
  std::string result() override { return ""; }  // nothing to read back: what it built is elsewhere
  /// What was written through it, taken where it went.
  std::string taken() { return to_.result(); }

 private:
  drift::core::emit::ISink& keep(drift::core::emit::ISink&) { return *this; }
  const std::unique_ptr<drift::core::emit::ISink> owned_ = drift::core::emit::SinkFactory::json(false);
  drift::core::emit::ISink& to_ = *owned_;
};

/// A use case describes into the sink it is lent and never reads it back (DS-458): seeing a diagram's layout or cells
/// through a sink with no text to give back still draws it, since the descriptions are handed the document itself.
TEST_F(TestSeeDesign, ALayoutAndItsCellsAreDrawnThroughASinkThatGivesNoTextBack) {
  const drift::ds::service::SeeDesign see(metamodel);
  for (const char* format : {"layout", "cells"}) {
    NoText sink;
    EXPECT_EQ(see.run(model, {{{"format", format}, {"diagram", "CL_P"}}}, sink).name, "default") << format;
    EXPECT_FALSE(sink.taken().empty()) << format;  // the drawing, written through it
  }
}

/// What the playground receives for an edit (UC-00008-1, DS-460): the design as one record (its artefacts, diagrams,
/// entities, where each is written, and the report), or a page of the manual; asked for the manual it needs no step.
TEST_F(TestPlayDesign, TheDesignIsOneRecordAndTheManualAPageOfIt) {
  const drift::ds::service::PlayDesign play(metamodel);
  EXPECT_EQ(play.name(), "play-design");
  const auto design = run(play, {{}});
  EXPECT_EQ(design.second, "default");
  for (const char* field : {"\"artefacts\":", "\"diagrams\":", "\"entities\":", "\"locations\":", "\"report\":"})
    EXPECT_NE(design.first.find(field), std::string::npos) << field;
  const auto manual = run(play, {{{"part", "manual"}, {"topic", ""}}});
  EXPECT_EQ(manual.second, "default");
  EXPECT_EQ(manual.first.rfind("{\"manual\":", 0), 0u) << manual.first.substr(0, 60);
  EXPECT_NE(manual.first.find("\"topics\":"), std::string::npos);
  EXPECT_FALSE(play.needs(model, {{{"part", "manual"}}}).has(drift::ds::check::Step::Rules));
  EXPECT_TRUE(play.needs(model, {{}}).has(drift::ds::check::Step::Rules));
}

}  // namespace
