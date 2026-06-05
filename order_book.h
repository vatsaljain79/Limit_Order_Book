#pragma once
#include "order.h"
#include <map>
#include <unordered_map>

class OrderBook {
private:
    std::map<uint32_t, Limit*, std::greater<uint32_t>> bids;
    std::map<uint32_t, Limit*, std::less<uint32_t>> asks;
    std::unordered_map<uint64_t, order*> order_map;
    Limit* best_bid;
    Limit* best_ask;

    void clean_empty_limit(uint32_t price, bool is_buy);

public:
    OrderBook();
    
    void process_order(uint64_t id, uint64_t trader_id, bool is_buy, uint32_t quantity, uint32_t price, uint64_t timestamp);
    void cancel_order(uint64_t id);
    void print_market_depth(int depth = 5);
};