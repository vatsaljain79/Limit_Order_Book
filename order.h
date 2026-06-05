#pragma once
#include <cstdint>

struct order {
    uint64_t id;
    uint64_t trader_id;
    bool is_buy;
    uint32_t quantity;
    uint32_t price;
    uint64_t timestamp;

    order* next;
    order* prev;

    order(uint64_t id, uint64_t trader_id, bool is_buy, uint32_t quantity, uint32_t price, uint64_t timestamp);
};

class Limit {
private:
    uint32_t price;
    
public:
    order* head;
    order* tail;
    uint32_t total_volume;

    Limit(uint32_t price);

    void add_order(order* new_order);
    void remove_order(order* order_to_remove);
    bool is_empty() const;
    uint32_t get_price() const;
    uint32_t get_total_volume() const;
};