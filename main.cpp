#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "order.hpp"
using namespace std;

// ---- shared state (every one of these is protected by its own mutex) ----
mutex queueMutex;
queue<string> incoming;       // raw messages waiting to be processed
bool producerDone = false;    // set to true when no more messages will arrive

mutex resultsMutex;
unordered_map<int, string> results;   // order id -> what happened (fast lookup by id)
int rejected = 0;

mutex logMutex;
ofstream logFile("orders.log");

void logEvent(const string& level, const string& text) {
    lock_guard<mutex> lock(logMutex);
    auto now = chrono::system_clock::to_time_t(chrono::system_clock::now());
    logFile << put_time(localtime(&now), "%Y-%m-%d %H:%M:%S") << " " << level << " " << text << "\n";
    logFile.flush();
}

// Producer: pretends to be a client sending messages
void producer(const vector<string>& messages) {
    for (const auto& m : messages) {
        {
            lock_guard<mutex> lock(queueMutex);
            incoming.push(m);
        }
        logEvent("INFO ", "received: " + m);
        this_thread::sleep_for(chrono::milliseconds(20));
    }
    lock_guard<mutex> lock(queueMutex);
    producerDone = true;
}

// Worker: takes messages off the queue and processes them
void worker(int workerId) {
    while (true) {
        string msg;
        {
            lock_guard<mutex> lock(queueMutex);
            if (incoming.empty()) {
                if (producerDone) return;   // nothing left and nothing coming
            } else {
                msg = incoming.front();
                incoming.pop();
            }
        }
        if (msg.empty()) {                  // queue was empty, wait a moment and try again
            this_thread::sleep_for(chrono::milliseconds(5));
            continue;
        }

        string error;
        unique_ptr<Order> order = parseOrder(msg, error);
        if (!order) {
            logEvent("ERROR", "rejected (" + error + "): " + msg);
            lock_guard<mutex> lock(resultsMutex);
            ++rejected;
            continue;
        }

        string outcome = order->execute();
        logEvent("INFO ", "worker " + to_string(workerId) + " executed " + outcome);
        lock_guard<mutex> lock(resultsMutex);
        results[order->getId()] = outcome;
    }
}

int main() {
    vector<string> messages = {
        "11=101|55=AAPL|54=1|38=100|40=2|44=190.5",
        "11=102|55=MSFT|54=2|38=50|40=1",
        "11=103|55=TSLA|54=1|38=20|40=2|44=250.0",
        "11=104|55=NVDA|54=1|38=-5|40=1",              // bad: negative quantity
        "11=105|55=GOOG|54=2|38=75|40=2|44=175.25",
        "11=106|55=AMZN|54=1|38=10|40=2",              // bad: limit order with no price
        "11=107|55=META|54=1|38=40|40=1",
        "garbage message",                             // bad: not FIX-style
        "11=109|55=IBM|54=2|38=30|40=2|44=140.0",
        "11=110|55=AAPL|54=2|38=60|40=1",
    };

    thread p(producer, cref(messages));
    thread w1(worker, 1);
    thread w2(worker, 2);

    p.join();
    w1.join();
    w2.join();

    // ---- summary ----
    vector<int> ids;
    for (const auto& [id, text] : results) ids.push_back(id);
    sort(ids.begin(), ids.end());

    cout << "Processed orders (sorted by id):\n";
    for (int id : ids) cout << "  " << results[id] << "\n";

    int buys = count_if(ids.begin(), ids.end(), [&](int id) {
        return results[id].find(" BUY ") != string::npos;
    });
    cout << "\nExecuted: " << results.size() << "  Rejected: " << rejected
         << "  Buys: " << buys << "\n";

    auto it = results.find(103);
    if (it != results.end()) cout << "Lookup order 103: " << it->second << "\n";
}
