#include "order_book.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <random>
#include <chrono>
#include <string>

// Helper to generate current timestamp proxy
uint64_t get_simulated_time() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()
    ).count();
}

// 1. Function to generate a randomized sequence of trading orders into a CSV
void generate_random_orders_csv(const std::string& filename, int total_orders) {
    std::ofstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Failed to create " << filename << "\n";
        return;
    }

    // Header structure matching order_book parser requirements
    file << "id,trader_id,is_buy,quantity,price,timestamp\n";

    std::mt19937 rng(1337); // Seeded random engine for consistent test baselines
    std::uniform_int_distribution<uint64_t> trader_dist(1, 100);   // 100 active participants
    std::uniform_int_distribution<int> side_dist(0, 1);            // 0 = Sell, 1 = Buy
    std::uniform_int_distribution<uint32_t> qty_dist(10, 500);     // Quantities between 10-500
    std::normal_distribution<double> price_dist(1000.0, 15.0);     // Mean price 1000 with variance

    uint64_t base_timestamp = get_simulated_time();

    for (int i = 1; i <= total_orders; ++i) {
        uint64_t id = i;
        uint64_t trader_id = trader_dist(rng);
        bool is_buy = side_dist(rng) == 1;
        uint32_t quantity = qty_dist(rng);
        
        // Ensure price stays positive and rounded to discrete units (integer ticks)
        uint32_t price = static_cast<uint32_t>(std::round(price_dist(rng)));
        if (price == 0) price = 1; 

        base_timestamp += 100; // Simulate 100ns spacing between arrivals

        file << id << "," << trader_id << "," << (is_buy ? 1 : 0) << "," 
             << quantity << "," << price << "," << base_timestamp << "\n";
    }

    file.close();
    std::cout << "Successfully generated " << total_orders << " orders inside " << filename << "\n";
}

// Simple structure to hold our test rows in memory to isolate parsing overhead from logic testing
struct CSVOrder {
    uint64_t id;
    uint64_t trader_id;
    bool is_buy;
    uint32_t quantity;
    uint32_t price;
    uint64_t timestamp;
};

// 2. Main benchmarking setup
int main() {
    const std::string test_file = "market_data.csv";
    const int NUM_ORDERS = 1000000; // 1 Million orders test run

    // Generate simulated orders file
    generate_random_orders_csv(test_file, NUM_ORDERS);

    // Pre-loading file content into a vector to measure pure OrderBook execution speed
    // and isolate IO bottleneck from our processing loop metric
    std::cout << "Loading CSV into memory for pure logic profiling...\n";
    std::ifstream file(test_file);
    std::string line;
    
    // Skip headers line
    std::getline(file, line);

    std::vector<CSVOrder> order_buffer;
    order_buffer.reserve(NUM_ORDERS);

    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string val;
        CSVOrder o;

        std::getline(ss, val, ','); o.id = std::stoull(val);
        std::getline(ss, val, ','); o.trader_id = std::stoull(val);
        std::getline(ss, val, ','); o.is_buy = (std::stoi(val) == 1);
        std::getline(ss, val, ','); o.quantity = std::stoul(val);
        std::getline(ss, val, ','); o.price = std::stoul(val);
        std::getline(ss, val, ','); o.timestamp = std::stoull(val);

        order_buffer.push_back(o);
    }
    file.close();

    std::cout << "Buffer fully cached. Initializing benchmark execution stage...\n";
    OrderBook book;

    // Start benchmark clock interval
    auto start_time = std::chrono::high_resolution_clock::now();

    for (const auto& o : order_buffer) {
        book.process_order(o.id, o.trader_id, o.is_buy, o.quantity, o.price, o.timestamp);
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    
    // Calculate performance statistics
    auto total_duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time).count();
    double seconds = total_duration / 1000000.0;
    double throughput = NUM_ORDERS / seconds;
    double latency_per_order = (total_duration * 1000.0) / NUM_ORDERS; // in nanoseconds

    std::cout << "\n================ BENCHMARK RESULTS ================\n";
    std::cout << "Processed orders     : " << NUM_ORDERS << "\n";
    std::cout << "Total processing time: " << seconds << " seconds\n";
    std::cout << "Engine Throughput    : " << throughput << " orders/sec\n";
    std::cout << "Avg Latency per order: " << latency_per_order << " ns\n";
    std::cout << "===================================================\n";

    return 0;
}

long int maino() {
    OrderBook book;

    std::cout << "--- Step 1: Adding passive limit orders ---\n";
    book.process_order(1, 101, true,  100, 980,  1000); // Buyer 101 wants at 980
    book.process_order(2, 102, true,  200, 990,  1010); // Buyer 102 wants at 990
    book.process_order(3, 103, false, 150, 1010, 1020); // Seller 103 wants at 1010
    book.process_order(4, 104, false, 250, 1020, 1030); // Seller 104 wants at 1020
    book.print_market_depth(2);

    std::cout << "--- Step 2: Adding an order at an existing level (Volume Aggregation) ---\n";
    book.process_order(5, 105, true,  150, 990,  1040); // Another buyer at 990
    book.print_market_depth(2);

    std::cout << "--- Step 3: Triggering a partial match execution ---\n";
    // Incoming aggressive seller wants to sell 250 shares down to 990
    // Should completely fill the 990 depth (200 + 150 = 350 available), leaving 100 at 990
    book.process_order(6, 106, false, 250, 990,  1050); 
    book.print_market_depth(2);

    std::cout << "--- Step 4: Testing Self-Trade Prevention (Cancel Both) ---\n";
    // Trader 105 currently owns the remaining 100 shares sitting at 990.
    // Let's have Trader 105 send an aggressive Sell order of 50 shares at 990.
    book.process_order(7, 105, false, 50, 990, 1060);
    book.print_market_depth(2);

    return 0;
}