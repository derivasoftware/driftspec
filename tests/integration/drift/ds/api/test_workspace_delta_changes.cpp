// @verifies VER-01541-1
#include <gtest/gtest.h>

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <string>

#include "drift/ds/api/Workspace.hpp"
#include "drift/ds/model/Metamodel.hpp"

namespace {

/// Two versions of one design (REQ-01540-1, REQ-01542-1): the class Cart renamed Basket, a class Till added, an
/// approved requirement reworded under its revision, a draft one reworded, an approved one revised with the approved
/// verification that verifies it following it to its next revision.
class TestWorkspaceDeltaChanges : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;

  static std::string design(bool later) {
    const std::string cart = later ? "Basket" : "Cart";
    const std::string rev = later ? "2" : "1";
    return "package shop {\n  module store {\n"
           "    requirement REQ-00001-1 {\n      status: approved\n      title: The cart shall total its lines\n      text: " +
           std::string(later ? "in cents" : "in euros") +
           "\n    }\n"
           "    requirement REQ-00002-1 {\n      status: draft\n      title: " +
           (later ? "The till shall open at nine" : "The till shall open") +
           "\n    }\n"
           "    requirement REQ-00003-" +
           rev + " {\n      status: " + (later ? "draft" : "approved") +
           "\n      title: The cart shall keep its lines\n"
           "      verification VER-00003-1 {\n        status: approved\n        title: Tests keep the lines\n"
           "        method: test\n      }\n    }\n"
           "    class " +
           cart + " {\n      @requirement REQ-00001-1\n      @requirement REQ-00003-" + rev +
           "\n      - lines: int\n      - owner: int\n      + total() -> int\n      + add(x: int) -> int\n    }\n" +
           (later ? "    class Till {\n      + open() -> int\n    }\n" : "") + "  }\n}\n";
  }

  nlohmann::json changes() const {
    const auto before = drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", design(false)}}, drift::ds::api::Output::Model);
    const auto after = drift::ds::api::Workspace::madeFor(metamodel, {{"shop.ds", design(true)}}, drift::ds::api::Output::Model);
    return nlohmann::json::parse(after.changesFrom(before, "v1", "v2"));
  }

  static std::map<std::string, nlohmann::json> marks(const nlohmann::json& doc) {
    std::map<std::string, nlohmann::json> out;
    for (const auto& m : doc["changes"]["marks"]) out[m["key"].get<std::string>()] = m;
    return out;
  }
};

/// The renamed class is one mark that says what it was, the new one is added, the reworded requirement is changed
/// with its field, the revised one is one mark that says what it was, its verification unchanged, and the two ticks
/// name the versions (REQ-01540-1).
TEST_F(TestWorkspaceDeltaChanges, MarksEachEntityOnceWithWhatHappenedToIt) {
  const nlohmann::json doc = changes();
  const auto m = marks(doc);
  ASSERT_TRUE(m.count("shop@store::Basket")) << doc.dump(1);
  EXPECT_EQ(m.at("shop@store::Basket")["mark"], "renamed");
  EXPECT_EQ(m.at("shop@store::Basket")["was"], nlohmann::json::array({"shop@store::Cart"}));
  EXPECT_EQ(m.at("shop@store::Basket")["fields"], nlohmann::json::array()) << "its name is the rename, not a changed field";
  ASSERT_TRUE(m.count("shop@store::Till"));
  EXPECT_EQ(m.at("shop@store::Till")["mark"], "added");
  ASSERT_TRUE(m.count("REQ-00001-1"));  // an artefact's key is its id
  EXPECT_EQ(m.at("REQ-00001-1")["mark"], "changed");
  EXPECT_EQ(m.at("REQ-00001-1")["fields"], nlohmann::json::array({"text"}));
  ASSERT_TRUE(m.count("REQ-00003-2"));  // the ladder's first rule that pairs it names it: renamed or revised
  EXPECT_EQ(m.at("REQ-00003-2")["was"], nlohmann::json::array({"REQ-00003-1"}));
  EXPECT_FALSE(m.count("REQ-00003-1"));
  EXPECT_TRUE(!m.count("VER-00003-1") || m.at("VER-00003-1")["mark"] != "changed");  // it followed REQ-00003 as it was
  EXPECT_EQ(doc["changes"]["before"]["revision"], "v1");
  EXPECT_EQ(doc["changes"]["after"]["revision"], "v2");
}

/// Only the approved requirement reworded under its revision is stale: not the draft, not the revised one, not the
/// verification that followed it to its next revision (REQ-01542-1).
// @verifies VER-01543-1
TEST_F(TestWorkspaceDeltaChanges, FindsTheApprovedArtefactChangedUnderItsRevision) {
  const nlohmann::json doc = changes();
  ASSERT_EQ(doc["findings"].size(), 1U) << doc["findings"].dump(1);
  EXPECT_EQ(doc["findings"][0]["code"], "W-REVISION-STALE");
  EXPECT_NE(doc["findings"][0]["message"].get<std::string>().find("REQ-00001-1"), std::string::npos);
  EXPECT_NE(doc["findings"][0]["message"].get<std::string>().find("write it as REQ-00001-2 and remove REQ-00001-1"), std::string::npos);
}

/// An approved verification whose list of tests goes, its tests citing it instead, says what it said: its list changed,
/// and it is not stale (REQ-01542-1).
// @verifies VER-01543-1
TEST_F(TestWorkspaceDeltaChanges, AnApprovedVerificationMayLoseItsListOfTestsUnderItsRevision) {
  const auto version = [this](const std::string& tests) {
    return drift::ds::api::Workspace::madeFor(
        metamodel,
        {{"shop.ds",
          "package shop {\n  requirement REQ-00001-1 {\n    status: approved\n    title: The cart shall total its lines\n"
          "    verification VER-00001-1 {\n      status: approved\n      title: Unit tests total the lines\n"
          "      method: test\n" +
              tests + "    }\n  }\n}\n"}},
        drift::ds::api::Output::Model);
  };
  const auto before = version("      tests:\n        tests/test_cart.cpp::TestCart.Totals\n");
  const auto after = version("");
  const nlohmann::json doc = nlohmann::json::parse(after.changesFrom(before, "v1", "v2"));
  const auto m = marks(doc);
  ASSERT_TRUE(m.count("VER-00001-1")) << doc.dump(1);
  EXPECT_EQ(m.at("VER-00001-1")["fields"], nlohmann::json::array({"tests"}));
  EXPECT_TRUE(doc["findings"].empty()) << doc["findings"].dump(1);
}

/// A parameter renamed is a change of the operation's params, and of nothing beside it: the facts tell each parameter
/// again one field a position, restated, which the delta never names (DS-1206).
TEST_F(TestWorkspaceDeltaChanges, ARenamedParameterIsAChangeOfItsParamsAlone) {
  const auto version = [this](const char* parameter) {
    return drift::ds::api::Workspace::madeFor(metamodel,
                                              {{"shop.ds", std::string("package shop {\n  module store {\n    class Cart {\n      + add(") +
                                                               parameter + ": int) -> int\n    }\n  }\n}\n"}},
                                              drift::ds::api::Output::Model);
  };
  const auto before = version("x");
  const auto after = version("y");
  const nlohmann::json doc = nlohmann::json::parse(after.changesFrom(before, "v1", "v2"));
  const auto m = marks(doc);
  ASSERT_TRUE(m.count("shop@store::Cart::add")) << doc.dump(1);
  EXPECT_EQ(m.at("shop@store::Cart::add")["mark"], "changed");
  const nlohmann::json& fields = m.at("shop@store::Cart::add")["fields"];
  EXPECT_NE(std::find(fields.begin(), fields.end(), "params"), fields.end()) << fields.dump();
  for (const auto& field : fields) EXPECT_NE(field.get<std::string>().rfind("@param.", 0), 0u) << fields.dump();
}

}  // namespace
