#include "order_book.h"
#include <algorithm>
#include <iostream>
#include <iomanip>

using namespace std;

void OrderBook::print_market_depth(int depth) {
    std::cout << "\n================ MARKET DEPTH ================\n";
    std::cout << std::setw(10) << "Side" << std::setw(12) << "Price" << std::setw(12) << "Volume" << "\n";
    std::cout << "----------------------------------------------\n";

    int count = 0;
    auto ask_it = asks.rbegin(); 
    if (asks.size() > static_cast<size_t>(depth)) {
        std::advance(ask_it, asks.size() - depth);
    }
    
    while (ask_it != asks.rend() && count < depth) {
        std::cout << std::setw(10) << "ASK" 
                  << std::setw(12) << ask_it->first 
                  << std::setw(12) << ask_it->second->get_total_volume() << "\n";
        ask_it++;
        count++;
    }

    uint32_t bid_p = best_bid ? best_bid->get_price() : 0;
    uint32_t ask_p = best_ask ? best_ask->get_price() : 0;
    std::cout << "---------------------------------------------- (Spread: " 
              << (ask_p > bid_p ? std::to_string(ask_p - bid_p) : "CRITICAL CROSS") << ")\n";

    count = 0;
    for (auto bid_it = bids.begin(); bid_it != bids.end() && count < depth; ++bid_it) {
        std::cout << std::setw(10) << "BID" 
                  << std::setw(12) << bid_it->first 
                  << std::setw(12) << bid_it->second->get_total_volume() << "\n";
        count++;
    }
    std::cout << "==============================================\n\n";
}

OrderBook::OrderBook() : best_bid(nullptr), best_ask(nullptr) {}

void OrderBook::clean_empty_limit(uint32_t price, bool is_buy) {
    if (is_buy) {
        delete bids[price];
        bids.erase(price);
        best_bid = bids.empty() ? nullptr : bids.begin()->second;
    } else {
        delete asks[price];
        asks.erase(price);
        best_ask = asks.empty() ? nullptr : asks.begin()->second;
    }
}

void OrderBook::process_order(uint64_t id, uint64_t trader_id, bool is_buy, uint32_t quantity, uint32_t price, uint64_t timestamp) {
    uint32_t rem_qty = quantity;

    if (is_buy) {
        while (rem_qty > 0 && best_ask && price >= best_ask->get_price()) {
            order* ask_order = best_ask->head;

            if (trader_id == ask_order->trader_id) {
                if (rem_qty < ask_order->quantity) {
                    ask_order->quantity -= rem_qty;
                    best_ask->total_volume -= rem_qty; 
                    rem_qty = 0; 
                    return; 
                } else {
                    rem_qty -= ask_order->quantity;
                    
                    order_map.erase(ask_order->id);
                    best_ask->remove_order(ask_order);
                    delete ask_order;

                    if (best_ask->is_empty()) {
                        clean_empty_limit(best_ask->get_price(), false);
                    }
                    continue; 
                }
            }

            uint32_t trade_qty = std::min(rem_qty, ask_order->quantity);
            ask_order->quantity -= trade_qty;
            rem_qty -= trade_qty;
            best_ask->total_volume -= trade_qty;

            if (ask_order->quantity == 0) {
                order_map.erase(ask_order->id);
                best_ask->remove_order(ask_order);
                delete ask_order;

                if (best_ask->is_empty()) {
                    clean_empty_limit(best_ask->get_price(), false);
                }
            }
        }
    } else { 
        while (rem_qty > 0 && best_bid && price <= best_bid->get_price()) {
            order* bid_order = best_bid->head;
            // std::cout << "Matching SELL order with BUY order: " << bid_order->id << " at price " << bid_order->price << " for quantity " << bid_order->quantity << "\n";

            if (trader_id == bid_order->trader_id) {
                // std::cout << "Self-trade detected for Trader " << trader_id << ". Activating Cancel Resting STP.\n";
                if (rem_qty < bid_order->quantity) {
                    bid_order->quantity -= rem_qty;
                    best_bid->total_volume -= rem_qty;
                    // std::cout << "Resting BUY order " << bid_order->id << " decremented. Remaining: " << bid_order->quantity << " shares.\n";
                    rem_qty = 0;
                    return;
                } else {
                    rem_qty -= bid_order->quantity;
                    // std::cout << "Resting BUY order " << bid_order->id << " completely canceled by STP rule.\n";
                    
                    order_map.erase(bid_order->id);
                    best_bid->remove_order(bid_order);
                    delete bid_order;

                    if (best_bid->is_empty()) {
                        clean_empty_limit(best_bid->get_price(), true);
                    }
                    continue;
                }
            }

            uint32_t trade_qty = std::min(rem_qty, bid_order->quantity);
            bid_order->quantity -= trade_qty;
            rem_qty -= trade_qty;
            best_bid->total_volume -= trade_qty;
            
            // std::cout << bid_order->quantity << " shares remaining in BUY order " << bid_order->id << " after matching with SELL order " << id << "\n";
            // std::cout << "Executed trade of quantity " << trade_qty << " at price " << bid_order->price << "\n";
            
            if (bid_order->quantity == 0) {
                order_map.erase(bid_order->id);
                best_bid->remove_order(bid_order);
                delete bid_order;
                // std::cout << "Empty BUY order removed from book\n";

                if (best_bid->is_empty()) {
                    clean_empty_limit(best_bid->get_price(), true);
                }
            }
        }
    }

    if (rem_qty == 0) return;

    order* resting_order = new order(id, trader_id, is_buy, rem_qty, price, timestamp);
    order_map[id] = resting_order;

    if (is_buy) {
        if (bids.find(price) == bids.end()) {
            bids[price] = new Limit(price);
        }
        bids[price]->add_order(resting_order);
        if (!best_bid || price > best_bid->get_price()) {
            best_bid = bids[price];
        }
    } else {
        if (asks.find(price) == asks.end()) {
            asks[price] = new Limit(price);
        }
        asks[price]->add_order(resting_order);
        if (!best_ask || price < best_ask->get_price()) {
            best_ask = asks[price];
        }
    }
}

void OrderBook::cancel_order(uint64_t id) {
    auto it = order_map.find(id);
    if (it == order_map.end()) return;

    order* order_to_cancel = it->second;
    uint32_t price = order_to_cancel->price;
    bool is_buy = order_to_cancel->is_buy;

    if (is_buy) {
        bids[price]->remove_order(order_to_cancel);
        if (bids[price]->is_empty()) {
            clean_empty_limit(price, true);
        }
    } else {
        asks[price]->remove_order(order_to_cancel);
        if (asks[price]->is_empty()) {
            clean_empty_limit(price, false);
        }
    }

    order_map.erase(it);
    delete order_to_cancel;
}