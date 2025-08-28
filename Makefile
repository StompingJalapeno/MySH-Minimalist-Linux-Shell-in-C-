# Simple Makefile for mysh C++ project
CXX = g++
CXXFLAGS = -Wall -std=c++17 -g
SRC = src/main.cpp src/parser.cpp src/executor.cpp src/builtins.cpp src/signals.cpp src/utils.cpp
OBJ = $(SRC:.cpp=.o)
INCLUDE = -Iinclude
TARGET = mysh

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDE) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)