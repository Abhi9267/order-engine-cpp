# Order Engine (C++17)

A small multithreaded order-processing program for Unix-like systems (tested on macOS).. It reads FIX-style order messages, turns them into order objects, processes them on worker threads, and logs everything.

I built this while learning C++ to get ready for a client-services engineering role. I wanted to practice classes and inheritance, threads and mutexes, and writing a log I could investigate with grep and tail. It's a learning project, not production code.

## What it does

1. A **producer thread** sends order messages like `11=101|55=AAPL|54=1|38=100|40=2|44=190.5` into a queue.
2. Two **worker threads** take messages off the queue, parse them, and execute them.
3. Bad messages (negative quantity, missing price, garbage text) are rejected and logged.
4. Every event is written to `orders.log` with a timestamp.
5. At the end it prints a summary sorted by order id.

## Design

- **Classes:** a base `Order` with a virtual `execute()`. `MarketOrder` and `LimitOrder` override it, so a new order type can be added without changing the processing loop.
- **Memory:** orders are held in `std::unique_ptr`, so nothing is freed by hand.
- **Threads:** the shared queue, the results map and the log file each have their own `std::mutex`, locked with `std::lock_guard`, so threads never touch shared data at the same time.
- **Data structures:** `std::queue` for waiting messages, `std::unordered_map` for fast lookup by order id, `std::sort` and `std::count_if` for the summary.

## FIX tags used

| Tag | Meaning |
|---|---|
| 11 | order id |
| 55 | symbol |
| 54 | side (1 = buy, 2 = sell) |
| 38 | quantity |
| 40 | order type (1 = market, 2 = limit) |
| 44 | limit price |

## Build and run

```
make
./orderengine
```

Then look at the log:

```
cat orders.log
grep ERROR orders.log
grep -c ERROR orders.log
tail -f orders.log
```

Needs g++ (or clang++) with C++17 support. Built and tested on macOS with Apple clang.

## Things I would improve next

- Workers currently check the queue every few milliseconds. A `std::condition_variable` would let them sleep until work arrives.
- Read messages from a file or a network socket instead of a hard-coded list.
- Add unit tests for the parser.
## What I learned

- Why every shared piece of data needs its own lock, and how a missing lock gives wrong results.
- Why a base class needs a virtual destructor.
- How to turn bad input into a clear error message instead of a crash.
