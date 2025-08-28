
// FILE: src/main.cpp
#include <iostream>
#include <string>
#include "../include/parser.hpp"
#include "../include/executor.hpp"
#include "../include/builtins.hpp"
#include "../include/signals.hpp"

int main() {
    setup_signal_handlers();

    std::string line;
    while (true) {
        std::cout << "mysh> ";
        if (!std::getline(std::cin, line)) {
            std::cout << "\n";
            break;
        }
        if (line.empty()) continue;

        auto pipeline = parse_pipeline(line);
        if (pipeline.empty()) continue;

        // if single stage and builtin, run directly
        if (pipeline.size() == 1 && is_builtin(pipeline[0])) {
            run_builtin(pipeline[0]);
            continue;
        }

        execute_pipeline(pipeline);
    }
    return 0;
}