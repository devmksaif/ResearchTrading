#pragma once
#include "MarketBar.h"
#include <limits>

class SessionManager {
private:
  double tokyoHigh = -std::numeric_limits<double>::infinity();
  double tokyoLow = std::numeric_limits<double>::infinity();

public:
  void updateSession(const MarketBar &bar);
  double getTokyoHigh() const;
  double getTokyoLow() const;
  double getNormalizedTimeSinceLondonOpen(const MarketBar &bar) const;
};
