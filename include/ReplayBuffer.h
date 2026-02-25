#pragma once
#include <random>
#include <vector>

struct Experience {
  std::vector<double> state;
  int action;
  double reward;
  std::vector<double> next_state;
  bool done;
};

class ReplayBuffer {
private:
  std::vector<Experience> memory;
  size_t capacity;
  size_t position = 0;

public:
  ReplayBuffer(size_t limit) : capacity(limit) { memory.reserve(limit); }

  void push(const Experience &exp) {
    if (memory.size() < capacity) {
      memory.push_back(exp);
    } else {
      memory[position] = exp;
    }
    position = (position + 1) % capacity;
  }

  std::vector<Experience> sample(size_t batch_size, std::mt19937 &rng) {
    std::vector<Experience> batch;
    std::uniform_int_distribution<size_t> dist(0, memory.size() - 1);
    for (size_t i = 0; i < batch_size; ++i) {
      batch.push_back(memory[dist(rng)]);
    }
    return batch;
  }

  size_t size() const { return memory.size(); }
};
