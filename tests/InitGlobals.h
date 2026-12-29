#pragma once

#include <gtest/gtest.h>

#include "Init.h"

class GlobalInit : public testing::Environment {
public:
  void SetUp() override {
    SandalBot::initGlobals();
  }
};