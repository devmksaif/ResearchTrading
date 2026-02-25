#include "ExecutionEngine.h"

ExecutionEngine::ExecutionEngine(double startingEquity)
    : initialEquity(startingEquity), equity(startingEquity),
      maxEquity(startingEquity), rng(42) {
  reset();
}

void ExecutionEngine::reset() {
  this->equity = initialEquity;
  this->realizedPnL = 0;
  this->unrealizedPnL = 0;
  this->currentPosition = TradingAction::HOLD;
  this->entryPrice = 0;
  this->stopLoss = 0;
  this->takeProfit = 0;
  this->positionSize = 0;
  this->tradesCount = 0;
  this->commissionPaid = 0;
  this->maxEquity = initialEquity;
  this->maxDrawdownAmount = 0;
}

StepResult ExecutionEngine::step(const MarketBar &bar, TradingAction action,
                                 double atr) {
  if (equity <= 0)
    return StepResult(0, 0, false, equity, currentDrawdown());

  double stepRealizedPnL = 0;
  double stepCommission = 0;
  bool openedTrade = false;

  if (currentPosition != TradingAction::HOLD) {
    checkStops(bar);
  }

  std::uniform_real_distribution<double> dist(0.0, 0.00005);

  if (action == TradingAction::ENTER_LONG &&
      currentPosition == TradingAction::HOLD) {
    double slippage = dist(rng);
    entryPrice = bar.closeAsk + slippage;
    double riskAmount = equity * 0.01;
    double stopDistance = atr * 1.5;
    if (stopDistance <= 0.0001)
      stopDistance = 0.0001;
    stopLoss = entryPrice - stopDistance;
    takeProfit = entryPrice + stopDistance * 2.0;

    positionSize = riskAmount / stopDistance;
    currentPosition = TradingAction::ENTER_LONG;

    stepCommission = positionSize * COMMISSION_PER_UNIT;
    equity -= stepCommission;
    commissionPaid += stepCommission;
    tradesCount++;
    openedTrade = true;
  } else if (action == TradingAction::ENTER_SHORT &&
             currentPosition == TradingAction::HOLD) {
    double slippage = dist(rng);
    entryPrice = bar.closeBid - slippage;
    double riskAmount = equity * 0.01;
    double stopDistance = atr * 1.5;
    if (stopDistance <= 0.0001)
      stopDistance = 0.0001;
    stopLoss = entryPrice + stopDistance;
    takeProfit = entryPrice - stopDistance * 2.0;

    positionSize = riskAmount / stopDistance;
    currentPosition = TradingAction::ENTER_SHORT;

    stepCommission = positionSize * COMMISSION_PER_UNIT;
    equity -= stepCommission;
    commissionPaid += stepCommission;
    tradesCount++;
    openedTrade = true;
  } else if (action == TradingAction::CLOSE_POSITION &&
             currentPosition != TradingAction::HOLD) {
    stepRealizedPnL = closePosition(bar);
  }

  updateUnrealizedPnL(bar);

  if (equity + unrealizedPnL > maxEquity) {
    maxEquity = equity + unrealizedPnL;
  } else {
    double currentDrawdownVal = maxEquity - (equity + unrealizedPnL);
    if (currentDrawdownVal > maxDrawdownAmount) {
      maxDrawdownAmount = currentDrawdownVal;
    }
  }

  return StepResult(stepRealizedPnL, stepCommission, openedTrade, equity,
                    currentDrawdown());
}

void ExecutionEngine::checkStops(const MarketBar &bar) {
  std::uniform_real_distribution<double> dist(0.0, 0.00005);

  if (currentPosition == TradingAction::ENTER_LONG) {
    if (bar.lowBid <= stopLoss) {
      double exitPrice = stopLoss - dist(rng);
      forceClose(exitPrice);
    } else if (bar.highBid >= takeProfit) {
      forceClose(takeProfit);
    }
  } else if (currentPosition == TradingAction::ENTER_SHORT) {
    if (bar.highAsk >= stopLoss) {
      double exitPrice = stopLoss + dist(rng);
      forceClose(exitPrice);
    } else if (bar.lowAsk <= takeProfit) {
      forceClose(takeProfit);
    }
  }
}

double ExecutionEngine::closePosition(const MarketBar &bar) {
  std::uniform_real_distribution<double> dist(0.0, 0.00005);
  double exitPrice = (currentPosition == TradingAction::ENTER_LONG)
                         ? bar.closeBid - dist(rng)
                         : bar.closeAsk + dist(rng);
  return forceClose(exitPrice) - (positionSize * COMMISSION_PER_UNIT);
}

double ExecutionEngine::forceClose(double exitPrice) {
  double pnl = 0;
  if (currentPosition == TradingAction::ENTER_LONG) {
    pnl = (exitPrice - entryPrice) * positionSize;
  } else if (currentPosition == TradingAction::ENTER_SHORT) {
    pnl = (entryPrice - exitPrice) * positionSize;
  }

  double comm = positionSize * COMMISSION_PER_UNIT;
  pnl -= comm;

  equity += pnl;
  realizedPnL += pnl;
  commissionPaid += comm;

  currentPosition = TradingAction::HOLD;
  positionSize = 0;
  entryPrice = 0;
  unrealizedPnL = 0;

  return pnl;
}

void ExecutionEngine::updateUnrealizedPnL(const MarketBar &bar) {
  if (currentPosition == TradingAction::HOLD) {
    unrealizedPnL = 0;
    return;
  }
  if (currentPosition == TradingAction::ENTER_LONG) {
    unrealizedPnL = (bar.closeBid - entryPrice) * positionSize;
  } else {
    unrealizedPnL = (entryPrice - bar.closeAsk) * positionSize;
  }
}

double ExecutionEngine::currentDrawdown() const {
  return maxEquity - (equity + unrealizedPnL);
}

TradingAction ExecutionEngine::getCurrentPosition() const {
  return currentPosition;
}
double ExecutionEngine::getUnrealizedPnL() const { return unrealizedPnL; }
double ExecutionEngine::getRealizedPnL() const { return realizedPnL; }
double ExecutionEngine::getEquity() const { return equity; }
int ExecutionEngine::getTradesCount() const { return tradesCount; }
