#include <gtest/gtest.h>

#include <string>

#include "drift/ds/model/NameForm.hpp"

namespace {

using drift::ds::model::NameForm;

/// What a written name is, read once (DS-734, REQ-00382-1).
class TestNameForm : public ::testing::Test {};

TEST_F(TestNameForm, ABareNameIsNeitherQualifiedNorAnArtefact) {
  const NameForm f = NameForm::of("Cart");
  EXPECT_FALSE(f.qualified);
  EXPECT_FALSE(f.absolute);
  EXPECT_FALSE(f.artefact);
  EXPECT_EQ(f.stem, 4u);
}

TEST_F(TestNameForm, AModulePathIsQualifiedAndAPackagePathAbsolute) {
  EXPECT_TRUE(NameForm::of("cart::Cart").qualified);
  EXPECT_FALSE(NameForm::of("cart::Cart").absolute);
  EXPECT_TRUE(NameForm::of("shop@cart::Cart").qualified);
  EXPECT_TRUE(NameForm::of("shop@cart::Cart").absolute);
}

TEST_F(TestNameForm, WhatAnOverloadsParametersHoldDoesNotQualifyIt) {
  EXPECT_FALSE(NameForm::of("add(std::string)").qualified);
  EXPECT_TRUE(NameForm::of("Cart::add(std::string)").qualified);
}

TEST_F(TestNameForm, AnArtefactsNameAndItsStem) {
  const NameForm bare = NameForm::of("REQ-00001");
  EXPECT_TRUE(bare.artefact);
  EXPECT_EQ(bare.stem, 9u);
  const NameForm revised = NameForm::of("REQ-00001-2");
  EXPECT_TRUE(revised.artefact);
  EXPECT_EQ(revised.stem, 9u);  // REQ-00001
}

}  // namespace
