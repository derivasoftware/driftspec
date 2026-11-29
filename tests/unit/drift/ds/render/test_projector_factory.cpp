#include <gtest/gtest.h>

#include <string>

#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"
#include "drift/ds/render/ClassProjector.hpp"
#include "drift/ds/render/ProjectorFactory.hpp"
#include "drift/ds/render/RequirementProjector.hpp"
#include "drift/ds/render/SequenceProjector.hpp"
#include "drift/ds/render/StateProjector.hpp"
#include "drift/ds/render/TableProjector.hpp"
#include "drift/ds/render/TourProjector.hpp"

namespace {

/// The one place that names the projectors (DS-369), by the kind of diagram they draw.
class TestProjectorFactory : public ::testing::Test {
 protected:
  template <typename Projector>
  bool makes(const std::string& kind) const {
    const auto projector = drift::ds::render::ProjectorFactory::of(kind, model, metamodel);
    return projector && dynamic_cast<const Projector*>(projector.get()) != nullptr;
  }

  const drift::ds::model::Metamodel metamodel;
  const drift::ds::model::Model model{metamodel};
};

TEST_F(TestProjectorFactory, EachKindIsDrawnByItsOwnProjector) {
  EXPECT_TRUE(makes<drift::ds::render::SequenceProjector>("sequence"));
  EXPECT_TRUE(makes<drift::ds::render::TourProjector>("tour"));
  EXPECT_TRUE(makes<drift::ds::render::RequirementProjector>("requirement"));
  EXPECT_TRUE(makes<drift::ds::render::StateProjector>("state"));
  EXPECT_TRUE(makes<drift::ds::render::TableProjector>("table"));
  EXPECT_TRUE(makes<drift::ds::render::ClassProjector>("class"));
}

TEST_F(TestProjectorFactory, AKindWithNoProjectorOfItsOwnIsDrawnAsAClassDiagram) {
  EXPECT_TRUE(makes<drift::ds::render::ClassProjector>(""));
  EXPECT_TRUE(makes<drift::ds::render::ClassProjector>("component"));
}

}  // namespace
