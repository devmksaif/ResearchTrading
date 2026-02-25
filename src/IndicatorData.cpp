#include "IndicatorData.h"
#include <algorithm>
#include <cmath>

IndicatorData::IndicatorData() { atrWindow.resize(WINDOW_SIZE, 0.0); }

void IndicatorData::update(const MarketBar &bar) {
  double midClose = bar.midClose();
  double midHigh = bar.midHigh();
  double midLow = bar.midLow();

  if (ema50 == -1) {
    ema50 = midClose;
    prevEma50 = midClose;
  } else {
    prevEma50 = ema50;
    ema50 = (midClose * (2.0 / 51.0)) + (ema50 * (1.0 - (2.0 / 51.0)));
  }

  double tr = midHigh - midLow;
  if (prevClose != -1) {
    tr = std::max(
        {tr, std::abs(midHigh - prevClose), std::abs(midLow - prevClose)});
  }

  if (atr14 == -1) {
    atr14 = tr;
  } else {
    atr14 = (atr14 * 13 + tr) / 14.0;
  }

  atrWindow[atrIndex] = atr14;
  atrIndex = (atrIndex + 1) % WINDOW_SIZE;
  if (atrCount < WINDOW_SIZE)
    atrCount++;

  if (averageSpread == -1) {
    averageSpread = bar.spreadPips;
  } else {
    averageSpread = (bar.spreadPips * (2.0 / 51.0)) +
                    (averageSpread * (1.0 - (2.0 / 51.0)));
  }

  prevClose = midClose;
}

double IndicatorData::getAtr14() const { return atr14; }

double IndicatorData::getEma50Slope() const {
  if (ema50 == -1 || prevEma50 == -1 || prevEma50 == 0)
    return 0;
  return (ema50 - prevEma50) / prevEma50 * 10000;
}

double IndicatorData::getSpreadRatio(double currentSpread) const {
  if (averageSpread <= 0)
    return 1.0;
  return currentSpread / averageSpread;
}

double IndicatorData::getAtrPercentile() const {
  if (atrCount == 0 || atr14 == -1)
    return 0.5;
  int smallerCount = 0;
  for (int i = 0; i < atrCount; i++) {
    if (atrWindow[i] < atr14)
      smallerCount++;
  }
  return (double)smallerCount / atrCount;
}
