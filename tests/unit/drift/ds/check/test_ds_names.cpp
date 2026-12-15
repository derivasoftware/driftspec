#include <gtest/gtest.h>

#include <string>

#include "drift/ds/check/DsNames.hpp"
#include "drift/ds/check/Resolver.hpp"
#include "drift/ds/model/Metamodel.hpp"
#include "drift/ds/model/Model.hpp"

namespace {

/// A written name resolved in a scope as DriftSpec's resolver resolves it (DS-1201 T4-0).
class TestDsNames : public ::testing::Test {
 protected:
  const drift::ds::model::Metamodel metamodel;
  drift::ds::model::Model model{metamodel};
};

TEST_F(TestDsNames, ANameResolvesAsTheResolverResolvesIt) {
  for (const auto& [id, scope] : {std::pair<std::string, std::string>{"p", ""}, {"p@m", "p"}, {"p@m::A", "p@m"}}) {
    drift::ds::model::Entity e;
    e.kind = scope.empty()  ? drift::ds::model::Kind::Package
             : scope == "p" ? drift::ds::model::Kind::Module
                            : drift::ds::model::Kind::Class;
    e.id = id;
    e.name = id.substr(id.find_last_of(":@") == std::string::npos ? 0 : id.find_last_of(":@") + 1);
    e.scope = scope;
    model.declare(e);
    if (!scope.empty()) model.relate({"contains", scope, id, {}, ""});
  }
  const drift::ds::check::Resolver resolver(model);
  const drift::ds::check::DsNames names(resolver);
  for (const std::string name : {"A", "p@m::A", "Nobody"}) EXPECT_EQ(names.resolve(name, "p@m"), resolver.resolve(name, "p@m"));
  EXPECT_EQ(names.resolve("A", "p@m"), "p@m::A");
}

}  // namespace
