#include "SessionManager.h"
#include <algorithm>
#include <cmath>

void SessionManager::updateSession(const MarketBar &bar) {
  // Basic approximate to UTC/London time natively using hour field.
  // Assuming Dukascopy is UTC, London is UTC+0/1. For simplicity we approximate
  // it exactly as the Java code would roughly map it.
  int hour = bar.getHour();
  int minute = bar.getMinute();

  // Tokyo session approx 00:00 - 06:00 London
  if (hour >= 0 && hour < 6) {
    double midHigh = bar.midHigh();
    double midLow = bar.midLow();

    if ((hour == 0 && minute == 0) || (hour == 0 && minute == 5)) {
      tokyoHigh = midHigh;
      tokyoLow = midLow;
    } else {
      tokyoHigh = std::max(tokyoHigh, midHigh);
      tokyoLow = std::min(tokyoLow, midLow);
    }
  }
}

double SessionManager::getTokyoHigh() const {
  return tokyoHigh == -std::numeric_limits<double>::infinity() ? 0 : tokyoHigh;
}

double SessionManager::getTokyoLow() const {
  return tokyoLow == std::numeric_limits<double>::infinity() ? 0 : tokyoLow;
}

double
SessionManager::getNormalizedTimeSinceLondonOpen(const MarketBar &bar) const {
  int hour = bar.getHour();
  int minute = bar.getMinute();

  int totalMinutes = hour * 60 + minute;
  int openTimeMin = 7 * 60;
  int closeWindowMin = 9 * 60 + 30;

  if (totalMinutes < openTimeMin || totalMinutes > closeWindowMin) {
    return 0.0;
  }

  int minutesSinceOpen = totalMinutes - openTimeMin;
  int totalWindowMinutes = 150; // 2.5 hours
  return std::min(1.0,
                  std::max(0.0, (double)minutesSinceOpen / totalWindowMinutes));
}
