#pragma once

#include "MarketBar.h"
#include <string>
#include <vector>

class CsvDataLoader {
public:
  static std::vector<MarketBar> load(const std::string &filePath);
};
