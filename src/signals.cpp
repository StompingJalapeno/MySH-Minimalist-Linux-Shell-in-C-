// FILE: src/signals.cpp
#include "../include/signals.hpp"
#include <csignal>

void setup_signal_handlers() {
    // ignore SIGINT in the shell; children will use default
    signal(SIGINT, SIG_IGN);
}
