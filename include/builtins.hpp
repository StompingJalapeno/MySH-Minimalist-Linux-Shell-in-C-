// FILE: include/builtins.hpp
#pragma once
#include "parser.hpp"

bool is_builtin(const Command &cmd);
void run_builtin(const Command &cmd);