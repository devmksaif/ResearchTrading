#pragma once
#include "DQNModel.h"
#include "ReplayBuffer.h"
#include <torch/torch.h>

class DQNAgent {
private:
  DQNModel policy_net;
  DQNModel target_net;
  torch::optim::Adam optimizer;
  ReplayBuffer replay_buffer;

  double gamma = 0.99;
  double epsilon = 1.0;
  double epsilon_min = 0.05;
  double epsilon_decay;
  int batch_size = 64;
  int target_update = 1000;
  int steps_done = 0;

  std::mt19937 rng;

public:
  DQNAgent(int state_dim, int action_dim);
  int selectAction(const std::vector<double> &state);
  void step(const std::vector<double> &state, int action, double reward,
            const std::vector<double> &next_state, bool done);
  void optimizeModel();
};
