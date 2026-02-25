#pragma once
#include "ExecutionEngine.h"
#include "IndicatorData.h"
#include "MarketBar.h"
#include "SessionManager.h"
#include "StepReply.h"
#include "TradingAction.h"
#include "TradingState.h"
#include <vector>

class TradingEnvironment {
private:
  std::vector<MarketBar> bars;
  int currentStep = 0;

  ExecutionEngine executionEngine;
  IndicatorData indicatorData;
  SessionManager sessionManager;

  TradingState buildState() const;

public:
  TradingEnvironment(const std::vector<MarketBar> &bars);

  TradingState reset();
  StepReply step(int action);
  bool isDone() const;

  const ExecutionEngine &getExecutionEngine() const;
};
