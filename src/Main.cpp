#include "CsvDataLoader.h"
#include "DQNAgent.h"
#include "PerformanceMetrics.h"
#include "TradingEnvironment.h"
#include <iostream>
#include <torch/torch.h>
#include <vector>

int main() {
  torch::set_num_threads(1);
  std::cout << "Starting RL Trading System (C++ LibTorch)..." << std::endl;

  std::vector<MarketBar> trainBars;
  try {
    std::cout << "Loading Data..." << std::endl;
    trainBars = CsvDataLoader::load("data/dukascopy/train/AUDJPY_5m.csv");
    std::cout << "Loaded " << trainBars.size() << " bars." << std::endl;
  } catch (const std::exception &e) {
    std::cerr << "Error loading data: " << e.what() << std::endl;
    return 1;
  }

  if (trainBars.empty()) {
    std::cerr << "No bars loaded. Check file path." << std::endl;
    return 1;
  }

  TradingEnvironment env(trainBars);
  DQNAgent agent(8, 4);

  std::cout << "Starting Training..." << std::endl;
  int num_epochs = 1;
  std::vector<double> historyEquity;

  for (int epoch = 0; epoch < num_epochs; ++epoch) {
    auto state = env.reset();
    historyEquity.clear();
    double total_reward = 0;

    int step = 0;
    while (!env.isDone()) {
      std::vector<double> state_arr = state.toArray();
      int action = agent.selectAction(state_arr);

      auto reply = env.step(action);
      agent.step(state_arr, action, reply.reward, reply.state.toArray(),
                 reply.done);

      state = reply.state;
      total_reward += reply.reward;

      historyEquity.push_back(env.getExecutionEngine().getEquity() +
                              env.getExecutionEngine().getUnrealizedPnL());

      if (step % 5000 == 0) {
        std::cout << "Epoch " << epoch << " Step " << step << " Reward "
                  << total_reward << std::endl;
      }
      step++;
    }
    std::cout << "Epoch " << epoch << " Total Reward: " << total_reward
              << std::endl;
  }

  std::cout << "Training Completed." << std::endl;

  PerformanceMetrics metrics;
  metrics.evaluate(env.getExecutionEngine(), historyEquity);
  metrics.printReport();

  return 0;
}
