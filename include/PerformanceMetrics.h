#pragma once
#include "ExecutionEngine.h"
#include <vector>

class PerformanceMetrics {
private:
  double totalReturnPercent = 0;
  double winRate = 0;
  double profitFactor = 0;
  double maxDrawdown = 0;
  double sharpeRatio = 0;
  std::vector<double> periodReturns;

public:
  void evaluate(const ExecutionEngine &engine,
                const std::vector<double> &historyEquity);
  void printReport() const;
};
