#pragma once

struct StepResult {
  double realizedPnL;
  double commission;
  bool openedTrade;
  double equity;
  double currentDrawdown;

  StepResult(double realizedPnL, double commission, bool openedTrade,
             double equity, double currentDrawdown)
      : realizedPnL(realizedPnL), commission(commission),
        openedTrade(openedTrade), equity(equity),
        currentDrawdown(currentDrawdown) {}
};
