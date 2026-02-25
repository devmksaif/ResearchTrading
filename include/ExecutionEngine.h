#pragma once
#include "MarketBar.h"
#include "StepResult.h"
#include "TradingAction.h"
#include <random>

class ExecutionEngine {
private:
  double equity;
  double initialEquity;
  double realizedPnL;
  double unrealizedPnL;

  TradingAction currentPosition = TradingAction::HOLD;
  double entryPrice;
  double stopLoss;
  double takeProfit;
  double positionSize;

  int tradesCount = 0;
  double commissionPaid = 0;
  double maxEquity = 0;
  double maxDrawdownAmount = 0;

  static constexpr double COMMISSION_PER_UNIT = 0.00003;
  std::mt19937 rng;

  void checkStops(const MarketBar &bar);
  double closePosition(const MarketBar &bar);
  double forceClose(double exitPrice);
  void updateUnrealizedPnL(const MarketBar &bar);

public:
  ExecutionEngine(double startingEquity);
  void reset();
  StepResult step(const MarketBar &bar, TradingAction action, double atr);

  double currentDrawdown() const;
  TradingAction getCurrentPosition() const;
  double getUnrealizedPnL() const;
  double getRealizedPnL() const;
  double getEquity() const;
  int getTradesCount() const;
};
