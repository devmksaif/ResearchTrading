#pragma once

#include <vector>

struct TradingState {
  double distTokyoHigh;
  double distTokyoLow;
  double atrPercentile;
  double emaSlope;
  double spreadRatio;
  double timeSinceLondonOpen;
  double positionEncoded; // -1 short, 0 flat, 1 long
  double unrealizedPnl;

  std::vector<double> toArray() const {
    return {distTokyoHigh, distTokyoLow,        atrPercentile,   emaSlope,
            spreadRatio,   timeSinceLondonOpen, positionEncoded, unrealizedPnl};
  }
};
