#pragma once

#include "MarketBar.h"
#include <vector>

class IndicatorData {
private:
  double ema50 = -1;
  double prevEma50 = -1;
  double atr14 = -1;
  double prevClose = -1;
  double averageSpread = -1;

  static const int WINDOW_SIZE = 1000;
  std::vector<double> atrWindow;
  int atrIndex = 0;
  int atrCount = 0;

public:
  IndicatorData();
  void update(const MarketBar &bar);
  double getAtr14() const;
  double getEma50Slope() const;
  double getSpreadRatio(double currentSpread) const;
  double getAtrPercentile() const;
};
