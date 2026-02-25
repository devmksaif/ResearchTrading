#include "CsvDataLoader.h"
#include <fstream>
#include <iostream>
#include <sstream>

std::vector<MarketBar> CsvDataLoader::load(const std::string &filePath) {
  std::vector<MarketBar> bars;
  std::ifstream file(filePath);
  if (!file.is_open()) {
    std::cerr << "Could not open file: " << filePath << std::endl;
    return bars; // return empty if not found
  }

  std::string line;
  bool isHeader = true;
  while (std::getline(file, line)) {
    if (isHeader) {
      isHeader = false;
      continue;
    }

    std::stringstream ss(line);
    std::string token;
    std::vector<std::string> parts;
    while (std::getline(ss, token, ',')) {
      parts.push_back(token);
    }

    if (parts.size() < 15)
      continue;

    MarketBar bar;
    // Parse "YYYY-MM-DD HH:MM:SS" ignoring optional "+00:00"
    bar.time = parts[0];
    try {
      bar.openBid = std::stod(parts[1]);
      bar.highBid = std::stod(parts[2]);
      bar.lowBid = std::stod(parts[3]);
      bar.closeBid = std::stod(parts[4]);
      bar.volume = std::stod(parts[5]);
      bar.openAsk = std::stod(parts[6]);
      bar.highAsk = std::stod(parts[7]);
      bar.lowAsk = std::stod(parts[8]);
      bar.closeAsk = std::stod(parts[9]);
      bar.spreadPips = std::stod(parts[14]);
      bars.push_back(bar);
    } catch (const std::exception &e) {
      std::cerr << "Format error parsing line: " << line
                << "\nError: " << e.what() << std::endl;
      continue; // Ignore malformed lines natively
    }
  }
  return bars;
}
