#include "PerformanceMetrics.h"
#include <cmath>
#include <iomanip>
#include <iostream>

void PerformanceMetrics::evaluate(const ExecutionEngine &engine,
                                  const std::vector<double> &historyEquity) {
  double initialEquity = 10000.0;
  double finalEquity = engine.getEquity() + engine.getUnrealizedPnL();

  totalReturnPercent = ((finalEquity - initialEquity) / initialEquity) * 100.0;
  maxDrawdown = engine.currentDrawdown();

  if (historyEquity.size() > 1) {
    double sumReturns = 0;
    double sumReturnsSq = 0;

    for (size_t i = 1; i < historyEquity.size(); i++) {
      double r =
          (historyEquity[i] - historyEquity[i - 1]) / historyEquity[i - 1];
      periodReturns.push_back(r);
      sumReturns += r;
    }
    double mean = sumReturns / periodReturns.size();
    for (double r : periodReturns) {
      sumReturnsSq += std::pow(r - mean, 2);
    }
    double stdDev = std::sqrt(sumReturnsSq / periodReturns.size());

    sharpeRatio = (stdDev == 0) ? 0 : (mean / stdDev) * std::sqrt(72576.0);
  }
}

void PerformanceMetrics::printReport() const {
  std::cout << "=== PERFORMANCE REPORT ===" << std::endl;
  std::cout << "Total Return:  " << std::fixed << std::setprecision(2)
            << totalReturnPercent << " %" << std::endl;
  std::cout << "Max Drawdown:  $" << std::fixed << std::setprecision(2)
            << maxDrawdown << std::endl;
  std::cout << "Sharpe Ratio:  " << std::fixed << std::setprecision(3)
            << sharpeRatio << std::endl;
  std::cout << "==========================" << std::endl;
}
