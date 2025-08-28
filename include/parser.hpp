// FILE: include/parser.hpp
#pragma once
#include <string>
#include <vector>

struct Command {
    std::vector<std::string> args; // argv-like
    std::string infile;
    std::string outfile;
    bool append = false; // true if >> used
    bool background = false; // true if & present (applies to whole pipeline typically)
};

// Parse a full command line into pipeline stages (commands separated by '|')
// Returns a vector of Command (one per pipeline stage)
std::vector<Command> parse_pipeline(const std::string &line);
