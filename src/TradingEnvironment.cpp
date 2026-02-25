#include "TradingEnvironment.h"
#include <iostream>

TradingEnvironment::TradingEnvironment(const std::vector<MarketBar> &bars)
    : bars(bars), executionEngine(10000) {
  reset();
}

TradingState TradingEnvironment::reset() {
  currentStep = 0;
  executionEngine.reset();
  indicatorData = IndicatorData();
  sessionManager = SessionManager();

  int warmupBars = 50;
  for (int i = 0; i < warmupBars && i < bars.size(); i++) {
    const MarketBar &bar = bars[i];
    sessionManager.updateSession(bar);
    indicatorData.update(bar);
    currentStep++;
  }
  return buildState();
}

StepReply TradingEnvironment::step(int actionValue) {
  TradingAction action = static_cast<TradingAction>(actionValue);
  const MarketBar &currentBar = bars[currentStep];

  double atr = indicatorData.getAtr14();
  double prevEquity =
      executionEngine.getEquity() + executionEngine.getUnrealizedPnL();
  StepResult result = executionEngine.step(currentBar, action, atr);
  double newEquity =
      executionEngine.getEquity() + executionEngine.getUnrealizedPnL();

  double reward = newEquity - prevEquity;

  // Penalize holding cash to force it to trade occasionally,
  // but don't penalize it so much it blows up randomly.
  if (action == TradingAction::HOLD &&
      executionEngine.getCurrentPosition() == TradingAction::HOLD) {
    reward -= 0.05;
  }

  currentStep++;
  if (!isDone()) {
    const MarketBar &nextBar = bars[currentStep];
    sessionManager.updateSession(nextBar);
    indicatorData.update(nextBar);
  }

  return StepReply(buildState(), reward, isDone());
}

bool TradingEnvironment::isDone() const {
  return currentStep >= bars.size() || executionEngine.getEquity() <= 0;
}

TradingState TradingEnvironment::buildState() const {
  if (isDone()) {
    TradingState empty = {0};
    return empty;
  }

  const MarketBar &currentBar = bars[currentStep];
  double atr = indicatorData.getAtr14();
  double normalizeDistance = (atr > 0) ? atr : 0.001;

  double tokyoHigh = sessionManager.getTokyoHigh();
  double tokyoLow = sessionManager.getTokyoLow();

  double distTokyoHigh =
      tokyoHigh > 0 ? (currentBar.midClose() - tokyoHigh) / normalizeDistance
                    : 0;
  double distTokyoLow =
      tokyoLow > 0 ? (currentBar.midClose() - tokyoLow) / normalizeDistance : 0;

  double atrPercentile = indicatorData.getAtrPercentile();
  double emaSlope = indicatorData.getEma50Slope();
  double spreadRatio = indicatorData.getSpreadRatio(currentBar.spreadPips);
  if (spreadRatio > 2.0)
    spreadRatio = 2.0; // Cap abnormal spreads

  double timeSinceOpen =
      sessionManager.getNormalizedTimeSinceLondonOpen(currentBar);

  double pos = 0;
  if (executionEngine.getCurrentPosition() == TradingAction::ENTER_LONG)
    pos = 1;
  else if (executionEngine.getCurrentPosition() == TradingAction::ENTER_SHORT)
    pos = -1;

  double unrlzd =
      executionEngine.getUnrealizedPnL() / executionEngine.getEquity();

  TradingState state;
  state.distTokyoHigh = distTokyoHigh;
  state.distTokyoLow = distTokyoLow;
  state.atrPercentile = atrPercentile;
  state.emaSlope = emaSlope;
  state.spreadRatio = spreadRatio;
  state.timeSinceLondonOpen = timeSinceOpen;
  state.positionEncoded = pos;
  state.unrealizedPnl = unrlzd;

  return state;
}

const ExecutionEngine &TradingEnvironment::getExecutionEngine() const {
  return executionEngine;
}
