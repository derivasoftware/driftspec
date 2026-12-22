#include <gtest/gtest.h>

#include <memory>
#include <set>
#include <string>
#include <typeinfo>
#include <vector>

#include "drift/ds/bind/NodeBinderFactory.hpp"

namespace {

/// The one place that names the concrete node binders (DS-404): it makes one of each, every one a different binder,
/// each handed back as the INodeBinder it is.
TEST(TestNodeBinderFactory, ItMakesOneBinderOfEachConstruct) {
  const drift::ds::bind::FieldBinder fields;
  const drift::ds::bind::AnnotationBinder annotations;
  const drift::ds::bind::ExtensionBinder extensions{annotations};
  const drift::ds::bind::TypeBinder types;
  const drift::ds::bind::SignatureBinder signatures{types};
  const drift::ds::bind::FormulaBinder formulas;
  const drift::ds::bind::MemberBodyBinder bodies{fields, annotations};
  const drift::ds::bind::MemberBinder members{types, signatures, bodies};
  const auto binders =
      drift::ds::bind::NodeBinderFactory::make(fields, annotations, extensions, types, signatures, formulas, bodies, members);
  ASSERT_EQ(binders.size(),
            15u);  // a module's variables have their own (DS-26), a deployment its own (DS-950), a style block its own (DS-1336)
  std::set<std::string> kinds;
  for (const auto& b : binders) {
    ASSERT_NE(b, nullptr);
    kinds.insert(typeid(*b).name());
  }
  EXPECT_EQ(kinds.size(), binders.size());  // no construct is bound twice
}

}  // namespace
