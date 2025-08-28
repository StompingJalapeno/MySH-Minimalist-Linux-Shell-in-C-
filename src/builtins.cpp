// FILE: src/builtins.cpp
#include "../include/builtins.hpp"
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <iostream>

bool is_builtin(const Command &cmd) {
    if (cmd.args.empty()) return false;
    const std::string &name = cmd.args[0];
    return (name == "cd" || name == "exit");
}

void run_builtin(const Command &cmd) {
    const std::string &name = cmd.args[0];
    if (name == "cd") {
        const char *dir = nullptr;
        if (cmd.args.size() > 1) dir = cmd.args[1].c_str();
        else dir = getenv("HOME");
        if (!dir) dir = "/";
        if (chdir(dir) != 0) perror("cd");
    } else if (name == "exit") {
        exit(0);
    }
}
