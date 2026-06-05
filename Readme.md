# Limit Order Book (LOB) Simulator

This project is a C++ implementation of a high-performance Limit Order Book (LOB), a central component in modern financial markets for matching buy and sell orders.

## About The Project

The simulator is designed to process a large volume of trading orders efficiently. It reads order data from a CSV file, processes each order by either matching it with existing orders on the book or adding it to the book, and can display the current market depth.

### Core Features:

*   **Order Processing**: Handles new incoming limit orders. If an order is marketable (e.g., a buy order at a price greater than or equal to the best sell price), it gets matched against the book. Otherwise, it's added to the book.
*   **Order Cancellation**: Supports the removal of existing orders from the book.
*   **Data Structures**:
    *   Bids and asks are stored in separate `std::map` containers, which keep the price levels sorted.
    *   Orders at the same price level are managed in a doubly-linked list (`Limit` class).
    *   An `std::unordered_map` provides fast O(1) average time complexity for order lookups by ID, which is crucial for cancellations.
*   **Simulation**: The `main` function includes a test harness that:
    1.  Generates a CSV file (`market_data.csv`) with a large number of randomized trading orders to simulate a realistic market scenario.
    2.  Loads and processes these orders, measuring the time taken to demonstrate performance.
    3.  Prints a snapshot of the order book's depth.

## Getting Started

### Prerequisites

You need a C++ compiler that supports C++11 or later (like g++).

### Compilation

To compile the project, run the following command in your terminal. The `-O3` flag enables aggressive optimizations for performance.

```bash
g++ -O3 main.cpp order.cpp order_book.cpp -o lob_simulator
```

### Execution

After successful compilation, an executable file named `lob_simulator` will be created. To run the simulation, execute the following command:

```bash
./lob_simulator
```

This will first generate a `market_data.csv` file with sample orders and then run the simulation using that data.

## Time Complexity Analysis

### 1. `process_order` (Passive Insertion)

- **Time Complexity:** $O(\log P)$
- **Analysis:** When an incoming order cannot be matched immediately, it enters the passive phase to be booked into the queue. Looking up the price tier or inserting a new `Limit` node into the `std::map` requires traversing a balanced Red-Black tree from root to leaf, which takes $O(\log P)$ operations, where `P` is the number of distinct price levels.
- Appending the order to the end of that price level's linked list takes $O(1)$ via the `tail` pointer.
- Storing the order pointer in the tracking hash map (`order_map`) takes $O(1)$ average time.

### 2. `process_order` (Aggressive Matching)

- **Time Complexity:** $O(1)$ Amortized (Average Case) / $O(K + M \cdot \log P)$ (Worst Case)
- **Analysis:**
  - **Amortized ($O(1)$):** Because you cache the `best_bid` and `best_ask` pointers, accessing the top of the book and matching quantities happens instantly in $O(1)$ time. Moving to the next order in the queue also takes $O(1)$ by following the `order->next` pointer. As long as matches stay within the same price tier, the tree map is never touched, and the runtime is entirely independent of the size of the book.
  - **Worst Case ($O(K + M \cdot \log P)$):** If a large incoming order consumes `K` resting orders across `M` different price levels, the engine must execute `clean_empty_limit` for each depleted level. Erasing a node from the Red-Black tree and rebalancing it scales logarithmically with the number of price tiers, taking $O(\log P)$ time for each of the `M` levels.

### 3. `cancel_order`

- **Time Complexity:** $O(1)$ Amortized (Average Case) / $O(\log P)$ (Worst Case)
- **Analysis:**
  - **Amortized ($O(1)$):** Locating the target order via its unique ID in the `order_map` takes $O(1)$ time on average using hash lookup. Removing that order node from its `Limit` linked list takes $O(1)$ absolute time because the doubly linked structure allows direct pointer modification (`prev` and `next`) without list traversal.
  - **Worst Case ($O(\log P)$):** If the canceled order happens to be the last remaining order at that specific price point, the engine must erase the empty price level from the tree map, shifting the operation into $O(\log P)$ time to rebalance the tree.
