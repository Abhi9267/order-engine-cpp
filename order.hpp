#pragma once
#include <map>
#include <memory>
#include <sstream>
#include <string>

// Base class: every order has an id, symbol, side, quantity and a price.
// execute() is virtual, so each order type can do its own thing.
class Order {
protected:
    int id;
    std::string symbol;
    char side;      // '1' = buy, '2' = sell (FIX tag 54)
    int qty;
    double price;

public:
    Order(int id, std::string symbol, char side, int qty, double price)
        : id(id), symbol(std::move(symbol)), side(side), qty(qty), price(price) {}

    virtual ~Order() = default;   // virtual destructor: safe to delete through a base pointer

    int getId() const { return id; }
    bool isBuy() const { return side == '1'; }

    virtual std::string execute() const = 0;

protected:
    std::string base() const {
        std::ostringstream out;
        out << "order " << id << " " << (isBuy() ? "BUY " : "SELL ") << qty << " " << symbol;
        return out.str();
    }
};

class MarketOrder : public Order {
public:
    using Order::Order;
    std::string execute() const override {
        return base() + " at market price";
    }
};

class LimitOrder : public Order {
public:
    using Order::Order;
    std::string execute() const override {
        std::ostringstream out;
        out << base() << " at limit " << price << " or better";
        return out.str();
    }
};

// Turn a FIX-style line like
//   "11=101|55=AAPL|54=1|38=100|40=2|44=190.5"
// into an Order. Returns nullptr if the message is invalid.
inline std::unique_ptr<Order> parseOrder(const std::string& line, std::string& error) {
    std::map<std::string, std::string> fields;
    std::stringstream ss(line);
    std::string part;
    while (std::getline(ss, part, '|')) {
        auto eq = part.find('=');
        if (eq == std::string::npos) {
            error = "bad field: " + part;
            return nullptr;
        }
        fields[part.substr(0, eq)] = part.substr(eq + 1);
    }

    for (const char* tag : {"11", "55", "54", "38", "40"}) {
        if (fields.find(tag) == fields.end()) {
            error = std::string("missing tag ") + tag;
            return nullptr;
        }
    }

    try {
        int id = std::stoi(fields["11"]);
        int qty = std::stoi(fields["38"]);
        char side = fields["54"][0];
        if (qty <= 0) { error = "quantity must be positive"; return nullptr; }
        if (side != '1' && side != '2') { error = "bad side"; return nullptr; }

        if (fields["40"] == "1") {
            return std::make_unique<MarketOrder>(id, fields["55"], side, qty, 0.0);
        }
        if (fields["40"] == "2") {
            if (fields.find("44") == fields.end()) { error = "limit order needs a price (44)"; return nullptr; }
            double price = std::stod(fields["44"]);
            if (price <= 0) { error = "price must be positive"; return nullptr; }
            return std::make_unique<LimitOrder>(id, fields["55"], side, qty, price);
        }
        error = "unknown order type " + fields["40"];
        return nullptr;
    } catch (const std::exception&) {
        error = "could not read a number";
        return nullptr;
    }
}
