#include "order.h"
#include <iostream>
using namespace std;

order::order(uint64_t id, uint64_t trader_id, bool is_buy, uint32_t quantity, uint32_t price, uint64_t timestamp)
    : id(id), trader_id(trader_id), is_buy(is_buy), quantity(quantity), price(price), timestamp(timestamp), next(nullptr), prev(nullptr) {}

Limit::Limit(uint32_t price) 
    : price(price), total_volume(0), head(nullptr), tail(nullptr) {}

void Limit::add_order(order* new_order) {
    total_volume += new_order->quantity;
    if (!head) {
        head = tail = new_order;
    } else {
        tail->next = new_order;
        new_order->prev = tail;
        tail = new_order;
    }
}

void Limit::remove_order(order* order_to_remove) {
    if (!order_to_remove) return;

    // total_volume -= order_to_remove->quantity;
    // cout<<"Removing order " << order_to_remove->id << " with quantity " << order_to_remove->quantity << " from limit " << price << "\n";
    // cout<<total_volume<<" remaining volume at this price level after removal\n";

    if (order_to_remove->prev) {
        order_to_remove->prev->next = order_to_remove->next;
    }
    if (order_to_remove->next) {
        order_to_remove->next->prev = order_to_remove->prev;
    }

    if (order_to_remove == head) {
        head = order_to_remove->next;
    }
    if (order_to_remove == tail) {
        tail = order_to_remove->prev;
    }
}

bool Limit::is_empty() const {
    return head == nullptr;
}

uint32_t Limit::get_price() const {
    return price;
}

uint32_t Limit::get_total_volume() const {
    return total_volume;
}