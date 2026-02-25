#include "DQNAgent.h"

DQNAgent::DQNAgent(int state_dim, int action_dim)
    : policy_net(state_dim, 128, action_dim),
      target_net(state_dim, 128, action_dim),
      optimizer(policy_net->parameters(), torch::optim::AdamOptions(0.0005)),
      replay_buffer(50000), rng(42) {

  // Copy weights from policy to target
  torch::autograd::GradMode::set_enabled(false);
  auto p_params = policy_net->named_parameters();
  auto t_params = target_net->named_parameters();
  for (auto &val : p_params) {
    t_params[val.key()].copy_(val.value());
  }
  torch::autograd::GradMode::set_enabled(true);

  // Epsilon decay over 200,000 steps from 1.0 to 0.05
  epsilon_decay = (1.0 - epsilon_min) / 100000.0;
}

int DQNAgent::selectAction(const std::vector<double> &state) {
  std::uniform_real_distribution<double> dist(0.0, 1.0);
  if (dist(rng) < epsilon) {
    std::uniform_int_distribution<int> action_dist(0, 3);
    return action_dist(rng);
  } else {
    torch::NoGradGuard no_grad;
    torch::Tensor state_tensor = torch::tensor(state).unsqueeze(0);
    auto q_values = policy_net->forward(state_tensor);
    return q_values.argmax(1).item<int>();
  }
}

void DQNAgent::step(const std::vector<double> &state, int action, double reward,
                    const std::vector<double> &next_state, bool done) {
  replay_buffer.push({state, action, reward, next_state, done});

  steps_done++;
  if (epsilon > epsilon_min) {
    epsilon -= epsilon_decay;
  }

  if (replay_buffer.size() > 500 && steps_done % 4 == 0) {
    optimizeModel();
  }

  if (steps_done % target_update == 0) {
    torch::NoGradGuard no_grad;
    auto p_params = policy_net->named_parameters();
    auto t_params = target_net->named_parameters();
    for (auto &val : p_params) {
      t_params[val.key()].copy_(val.value());
    }
  }
}

void DQNAgent::optimizeModel() {
  auto batch = replay_buffer.sample(batch_size, rng);

  int state_dim = batch[0].state.size();
  std::vector<float> states_data;
  std::vector<float> next_states_data;
  std::vector<int64_t> actions_data;
  std::vector<float> rewards_data;
  std::vector<float> dones_data;

  states_data.reserve(batch_size * state_dim);
  next_states_data.reserve(batch_size * state_dim);
  actions_data.reserve(batch_size);
  rewards_data.reserve(batch_size);
  dones_data.reserve(batch_size);

  for (const auto &exp : batch) {
    states_data.insert(states_data.end(), exp.state.begin(), exp.state.end());
    next_states_data.insert(next_states_data.end(), exp.next_state.begin(),
                            exp.next_state.end());
    actions_data.push_back(exp.action);
    rewards_data.push_back(exp.reward);
    dones_data.push_back(exp.done ? 1.0f : 0.0f);
  }

  torch::Tensor state_batch =
      torch::from_blob(states_data.data(), {batch_size, state_dim},
                       torch::kFloat32)
          .clone();
  torch::Tensor action_batch =
      torch::from_blob(actions_data.data(), {batch_size, 1}, torch::kInt64)
          .clone();
  torch::Tensor reward_batch =
      torch::from_blob(rewards_data.data(), {batch_size}, torch::kFloat32)
          .clone();
  torch::Tensor next_state_batch =
      torch::from_blob(next_states_data.data(), {batch_size, state_dim},
                       torch::kFloat32)
          .clone();
  torch::Tensor done_batch =
      torch::from_blob(dones_data.data(), {batch_size}, torch::kFloat32)
          .clone();

  // Q(s, a)
  auto state_action_values =
      policy_net->forward(state_batch).gather(1, action_batch).squeeze(1);

  // max Q(s', a)
  torch::Tensor next_state_values = torch::zeros({batch_size}, torch::kFloat32);
  {
    torch::NoGradGuard no_grad;
    next_state_values =
        std::get<0>(target_net->forward(next_state_batch).max(1));
  }

  // Expected Q values
  // Scale down the reward slightly to stabilize the network
  auto expected_state_action_values =
      (reward_batch * 0.1) + (gamma * next_state_values * (1 - done_batch));

  // Huber loss
  auto loss =
      torch::smooth_l1_loss(state_action_values, expected_state_action_values);

  optimizer.zero_grad();
  loss.backward();
  torch::nn::utils::clip_grad_value_(policy_net->parameters(), 1.0);
  optimizer.step();
}
