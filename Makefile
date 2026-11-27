CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -pthread

orderengine: main.cpp order.hpp
	$(CXX) $(CXXFLAGS) main.cpp -o orderengine

clean:
	rm -f orderengine orders.log
