#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/core/delta/Correspondence.hpp"
#include "drift/core/delta/ModelDelta.hpp"
#include "drift/core/delta/Pair.hpp"
#include "drift/core/delta/Rule.hpp"
#include "drift/ds/export/StaleRevisions.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

using drift::core::delta::Correspondence;
using drift::core::delta::ModelDelta;
using drift::ds::exporter::StaleRevisions;

drift::ds::model::Entity artefact(drift::ds::model::Kind kind, const std::string& name, const std::string& status) {
  drift::ds::model::Entity e;
  e.kind = kind;
  e.scope = "p@m";
  e.name = name;
  e.id = "p@m::" + name;
  e.fields["status"] = status;
  e.location.file = "p.ds";
  e.location.line = 7;
  return e;
}

/// Two versions of one design, as the delta between their facts reads them (REQ-01542-1): an approved requirement, a
/// draft one and an approved verification in both; REQ-00003-1 revised to REQ-00003-2 between them.
class TestStaleRevisions : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model before{metamodel};
  drift::ds::model::Model after{metamodel};
  ModelDelta delta;
  Correspondence pairs{{}, {}, {}};

  void SetUp() override {
    for (auto* model : {&before, &after}) {
      model->declare(artefact(drift::ds::model::Kind::Requirement, "REQ-00001-1", "approved"));
      model->declare(artefact(drift::ds::model::Kind::Requirement, "REQ-00002-1", "draft"));
      model->declare(artefact(drift::ds::model::Kind::Verification, "VER-00001-1", "approved"));
    }
    before.declare(artefact(drift::ds::model::Kind::Requirement, "REQ-00003-1", "approved"));
    after.declare(artefact(drift::ds::model::Kind::Requirement, "REQ-00003-2", "draft"));
    drift::core::delta::Pair revised;
    revised.before = "p@m::REQ-00003-1";
    revised.after = "p@m::REQ-00003-2";
    revised.level = 3;
    revised.rule = drift::core::delta::Rule::Lineage;
    pairs = Correspondence({revised}, {}, {});
  }

  std::vector<drift::core::finding::Finding> stale() const { return StaleRevisions::of(metamodel, before, after, delta, pairs); }
};

/// An approved artefact whose text changed under its revision is W-REVISION-STALE at its place after, naming what
/// changed and the revision to write (REQ-01542-1).
TEST_F(TestStaleRevisions, FindsAnApprovedArtefactWhoseClaimChanged) {
  delta.changed.push_back({"p@m::REQ-00001-1", "requirement", {"rationale", "text"}});
  const auto found = stale();
  ASSERT_EQ(found.size(), 1U);
  EXPECT_EQ(found[0].code, "W-REVISION-STALE");
  EXPECT_EQ(found[0].subject, "p@m::REQ-00001-1");
  EXPECT_EQ(found[0].location.line, 7);
  EXPECT_NE(found[0].message.find("rationale, text"), std::string::npos) << found[0].message;
  EXPECT_NE(found[0].message.find("REQ-00001-2"), std::string::npos) << found[0].message;
}

/// A status, tags or owner alone, and anything of a draft, are never stale (REQ-01542-1).
TEST_F(TestStaleRevisions, LeavesAStatusAloneAndADraftAlone) {
  delta.changed.push_back({"p@m::REQ-00001-1", "requirement", {"owner", "status", "tags"}});
  delta.changed.push_back({"p@m::REQ-00002-1", "requirement", {"text", "title"}});
  EXPECT_TRUE(stale().empty());
}

/// The tests a verification lists are links to what runs, not its claim: a list changed, or gone, is never stale
/// (REQ-01542-1).
TEST_F(TestStaleRevisions, LeavesAVerificationsListOfTestsAlone) {
  delta.changed.push_back({"p@m::VER-00001-1", "verification", {"tests"}});
  EXPECT_TRUE(stale().empty());
}

/// A verification's method and its verifies links are its claim: another method, or a link to another requirement, is
/// stale, and the list of tests that changed with them is not named (REQ-01542-1).
TEST_F(TestStaleRevisions, CountsAVerificationsMethodAndItsLinks) {
  delta.changed.push_back({"p@m::VER-00001-1", "verification", {"method", "tests"}});
  delta.relationsAdded.push_back({"verifies", "p@m::VER-00001-1", "p@m::REQ-00002-1"});
  const auto found = stale();
  ASSERT_EQ(found.size(), 1U);
  EXPECT_NE(found[0].message.find("its method, verifies changed"), std::string::npos) << found[0].message;
}

/// A link that follows its target to the target's next revision, as the ladder paired them, is no change (REQ-01542-1).
TEST_F(TestStaleRevisions, LetsALinkFollowItsTargetsNextRevision) {
  delta.relationsRemoved.push_back({"verifies", "p@m::VER-00001-1", "p@m::REQ-00003-1"});
  delta.relationsAdded.push_back({"verifies", "p@m::VER-00001-1", "p@m::REQ-00003-2"});
  EXPECT_TRUE(stale().empty());
}

}  // namespace
