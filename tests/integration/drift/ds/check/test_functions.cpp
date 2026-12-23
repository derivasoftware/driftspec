// @verifies VER-00059-1
#include <gtest/gtest.h>

#include <map>
#include <nlohmann/json.hpp>

#include "IrJson.hpp"
#include "drift/core/parse/Parser.hpp"
#include "drift/ds/bind/Binder.hpp"
#include "drift/ds/check/Checker.hpp"
#include "drift/ds/check/Steps.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/parse/DriftSpecLanguage.hpp"
#include "drift/ds/render/IrExport.hpp"

namespace {

/// Functions of a module (F1-F5) over tests/corpus/functions/functions.ds, whose `!` comments are the oracle.
class TestFunctions : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
  std::map<std::string, int> byCode;

  void SetUp() override {
    drift::core::parse::Parser parser{drift::ds::parse::DriftSpecLanguage::language()};
    drift::ds::bind::Binder binder(model, metamodel);
    for (const auto& f : parser.parseDirectory(std::string(DRIFTSPEC_CORPUS_DIR) + "/functions")) {
      ASSERT_FALSE(f.hasSyntaxErrors) << f.path;
      binder.bind(f);
    }
    drift::ds::check::CheckerFactory::make(model, metamodel)->run(binder.notes());
    for (const auto& f : model.findings()) ++byCode[f.code];
  }

  std::string field(const std::string& id, const std::string& key) const {
    const drift::ds::model::Entity* e = model.find(id);
    if (!e) return "<no entity " + id + ">";
    auto it = e->fields.find(key);
    return it == e->fields.end() ? "" : it->second;
  }

  bool related(const std::string& kind, const std::string& from, const std::string& to) const {
    for (const auto& r : model.index().all()) {
      if (r.kind == kind && r.from == from && r.to == to) return true;
    }
    return false;
  }

  nlohmann::json render(const std::string& diagram) const {
    return nlohmann::json::parse(drift::ds::test::irJson(drift::ds::render::IrExport(model, metamodel), "diagram:" + diagram));
  }
};

// @verifies VER-00058-1
TEST_F(TestFunctions, TheOracleFindingsAndNothingElse) {
  EXPECT_EQ(byCode["E-DUPLICATE-IDENTITY"], 1);  // label(Loaf) twice; label of a vector is an overload (DS-455)
  EXPECT_EQ(byCode["E-MSG-ARITY"], 1);
  EXPECT_EQ(byCode["W-MSG-UNDECLARED"], 0);  // prove and shelf nobody designs: text (DS-18)
  EXPECT_EQ(model.findings().size(), 2u);
}

TEST_F(TestFunctions, AFunctionIsAnOperationOfItsModule) {
  const drift::ds::model::Entity* batch = model.find("bakery@oven::batch");
  ASSERT_NE(batch, nullptr);
  EXPECT_EQ(batch->kind, drift::ds::model::Kind::Function);
  EXPECT_EQ(batch->scope, "bakery@oven");
  EXPECT_TRUE(related("contains", "bakery@oven", "bakery@oven::batch"));
  EXPECT_EQ(field("bakery@oven::batch", "params"), "book: OrderBook, day: std::string");
  EXPECT_EQ(field("bakery@oven::batch", "returns"), "std::vector<Loaf>");
  EXPECT_EQ(field("bakery@oven::batch", "visibility"), "+");  // public when nothing is written
  EXPECT_EQ(field("bakery@oven::_weigh", "visibility"), "-");
  EXPECT_EQ(model.find("bakery@requests::get"), nullptr);  // F5: what nobody designs is not declared
}

TEST_F(TestFunctions, ItsSignatureGivesUseAndItsBodyIsAMethods) {
  EXPECT_TRUE(related("uses", "bakery@oven::batch", "bakery@oven::OrderBook"));
  EXPECT_TRUE(related("uses", "bakery@oven::batch", "bakery@oven::Loaf"));  // through std::vector<Loaf>
  EXPECT_TRUE(related("satisfies", "bakery@oven::batch", "REQ-00900-1"));
  EXPECT_EQ(field("bakery@oven::batch", "note"), "the one list the oven is filled from");
}

// @verifies VER-00060-1
TEST_F(TestFunctions, ItsBehaviourRunsOnItsParametersAndCallsItsNeighbours) {
  ASSERT_NE(model.find("bakery@oven::batch::sequence"), nullptr);
  EXPECT_TRUE(related("calls", "bakery@oven::batch::sequence::m0", "bakery@oven::OrderBook::orders"));  // a parameter
  EXPECT_TRUE(related("calls", "bakery@oven::batch::sequence::m1", "bakery@oven::_weigh"));             // a neighbour
  // a method reaches a function of its module, and one of another module by its name
  EXPECT_TRUE(related("calls", "bakery@counter::Baker::open::sequence::m0", "bakery@counter::ring"));
  EXPECT_TRUE(related("calls", "bakery@counter::Baker::open::sequence::m1", "bakery@oven::batch"));
  EXPECT_TRUE(related("expands-to", "bakery@counter::Baker::open::sequence::m1", "bakery@oven::batch::sequence"));
  EXPECT_TRUE(related("couples-transient", "bakery@counter::Baker::open::sequence", "bakery@oven::batch"));
}

// @verifies VER-00061-1
TEST_F(TestFunctions, AClassDiagramDrawsEachFunctionAsABox) {
  const nlohmann::json ir = render("CL_Oven");
  const nlohmann::json* batch = nullptr;
  for (const auto& n : ir["nodes"]) {
    if (n["id"] == "bakery@oven::batch") batch = &n;
  }
  ASSERT_NE(batch, nullptr);
  EXPECT_EQ((*batch)["classifier"], "function");
  EXPECT_EQ((*batch)["label"], "batch");
  EXPECT_EQ((*batch)["parent"], "bakery@oven");
  bool uses = false;
  for (const auto& e : ir["edges"])
    uses |= e["from"] == "bakery@oven::batch" && e["to"] == "bakery@oven::OrderBook" && e["kind"] == "dependency";
  EXPECT_TRUE(uses);
}

// @verifies VER-00060-1
TEST_F(TestFunctions, ASequenceOfAFunctionRunsOnItsModule) {
  const nlohmann::json ir = render("SEQ_Batch");
  bool module = false, entry = false;
  for (const auto& n : ir["nodes"]) module |= n["id"] == "bakery@oven" && n["label"] == "oven";
  for (const auto& e : ir["edges"]) entry |= e["from"] == "caller" && e["to"] == "bakery@oven";
  EXPECT_TRUE(module);
  EXPECT_TRUE(entry);
}

}  // namespace
