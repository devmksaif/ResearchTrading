#pragma once

#include <string>

struct MarketBar {
    std::string time;

    double openBid;
    double highBid;
    double lowBid;
    double closeBid;

    double openAsk;
    double highAsk;
    double lowAsk;
    double closeAsk;

    double volume;
    double spreadPips;

    double midClose() const {
        return (closeBid + closeAsk) / 2.0;
    }

    double midHigh() const {
        return (highBid + highAsk) / 2.0;
    }

    double midLow() const {
        return (lowBid + lowAsk) / 2.0;
    }

    // Helper to get hour of day (assuming "YYYY-MM-DD HH:MM:SS" format)
    int getHour() const {
        if (time.length() >= 13) {
            return std::stoi(time.substr(11, 2));
        }
        return 0;
    }

    int getMinute() const {
        if (time.length() >= 16) {
            return std::stoi(time.substr(14, 2));
        }
        return 0;
    }
};
