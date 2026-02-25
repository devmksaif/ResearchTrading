#pragma once
#include "TradingState.h"

struct StepReply {
  TradingState state;
  double reward;
  bool done;

  StepReply(const TradingState &state, double reward, bool done)
      : state(state), reward(reward), done(done) {}
};
