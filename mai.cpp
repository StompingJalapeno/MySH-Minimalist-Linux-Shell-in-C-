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


// FILE: include/executor.hpp
#pragma once
#include "parser.hpp"
#include <vector>

void execute_pipeline(std::vector<Command> &pipeline);


// FILE: include/builtins.hpp
#pragma once
#include "parser.hpp"

bool is_builtin(const Command &cmd);
void run_builtin(const Command &cmd);


// FILE: include/signals.hpp
#pragma once

void setup_signal_handlers();


// FILE: include/utils.hpp
#pragma once
#include <string>

inline void trim(std::string &s) {
    // remove trailing and leading whitespace
    const char* ws = " \n\r\t";
    while (!s.empty() && strchr(ws, s.back())) s.pop_back();
    size_t i = 0;
    while (i < s.size() && strchr(ws, s[i])) ++i;
    if (i > 0) s.erase(0, i);
}


// FILE: src/parser.cpp
#include "../include/parser.hpp"
#include "../include/utils.hpp"
#include <sstream>
#include <iostream>

std::vector<Command> parse_pipeline(const std::string &line_in) {
    std::string s = line_in;
    trim(s);
    std::vector<Command> pipeline;
    if (s.empty()) return pipeline;

    // Insert spaces around special tokens, but keep '>>' together.
    std::string spaced;
    for (size_t i = 0; i < s.size();) {
        if (s[i] == '>' && i + 1 < s.size() && s[i+1] == '>') {
            spaced += ' ';
            spaced += '>';
            spaced += '>';
            spaced += ' ';
            i += 2;
        } else if (s[i] == '>' || s[i] == '<' || s[i] == '|' || s[i] == '&') {
            spaced += ' ';
            spaced += s[i];
            spaced += ' ';
            i++;
        } else {
            spaced += s[i];
            i++;
        }
    }

    std::istringstream iss(spaced);
    std::string tok;
    Command cur;
    while (iss >> tok) {
        if (tok == "|") {
            // end current command
            trim(cur.infile); trim(cur.outfile);
            pipeline.push_back(cur);
            cur = Command();
        } else if (tok == "<") {
            if (!(iss >> tok)) break;
            cur.infile = tok;
        } else if (tok == ">") {
            if (!(iss >> tok)) break;
            cur.outfile = tok;
            cur.append = false;
        } else if (tok == ">>") {
            if (!(iss >> tok)) break;
            cur.outfile = tok;
            cur.append = true;
        } else if (tok == "&") {
            // background for the whole pipeline; we mark it on this command (will be propagated later)
            cur.background = true;
        } else {
            cur.args.push_back(tok);
        }
    }
    // push last
    if (!cur.args.empty() || !cur.infile.empty() || !cur.outfile.empty() || cur.background) {
        trim(cur.infile); trim(cur.outfile);
        pipeline.push_back(cur);
    }

    // If any stage has background true, propagate to all stages (background applies to entire pipeline)
    bool bg = false;
    for (auto &c : pipeline) if (c.background) { bg = true; break; }
    if (bg) for (auto &c : pipeline) c.background = true;

    return pipeline;
}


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


// FILE: src/signals.cpp
#include "../include/signals.hpp"
#include <csignal>

void setup_signal_handlers() {
    // ignore SIGINT in the shell; children will use default
    signal(SIGINT, SIG_IGN);
}


// FILE: src/executor.cpp
#include "../include/executor.hpp"
#include "../include/utils.hpp"
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <iostream>
#include <vector>

static void run_child_command(const Command &cmd, int in_fd, int out_fd) {
    // reset SIGINT behavior
    signal(SIGINT, SIG_DFL);

    if (in_fd != STDIN_FILENO) {
        if (dup2(in_fd, STDIN_FILENO) < 0) { perror("dup2 in"); _exit(1); }
    }
    if (out_fd != STDOUT_FILENO) {
        if (dup2(out_fd, STDOUT_FILENO) < 0) { perror("dup2 out"); _exit(1); }
    }

    // handle redirections for the first/last stages
    if (!cmd.infile.empty()) {
        int fd = open(cmd.infile.c_str(), O_RDONLY);
        if (fd < 0) { perror("open infile"); _exit(1); }
        if (dup2(fd, STDIN_FILENO) < 0) { perror("dup2 infile"); _exit(1); }
        close(fd);
    }
    if (!cmd.outfile.empty()) {
        int flags = O_WRONLY | O_CREAT | (cmd.append ? O_APPEND : O_TRUNC);
        int fd = open(cmd.outfile.c_str(), flags, 0644);
        if (fd < 0) { perror("open outfile"); _exit(1); }
        if (dup2(fd, STDOUT_FILENO) < 0) { perror("dup2 outfile"); _exit(1); }
        close(fd);
    }

    // build argv
    std::vector<char*> argv;
    for (const auto &a : cmd.args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    execvp(argv[0], argv.data());
    perror("execvp");
    _exit(1);
}

void execute_pipeline(std::vector<Command> &pipeline) {
    if (pipeline.empty()) return;

    // If single stage and builtin -> run in parent
    if (pipeline.size() == 1 && is_builtin(pipeline[0])) {
        run_builtin(pipeline[0]);
        return;
    }

    size_t n = pipeline.size();
    std::vector<int> pipes;
    pipes.resize((n > 1) ? 2*(n-1) : 0);
    for (size_t i = 0; i + 1 < n; ++i) {
        int p[2];
        if (pipe(p) < 0) { perror("pipe"); return; }
        pipes[2*i] = p[0]; // read
        pipes[2*i+1] = p[1]; // write
    }

    std::vector<pid_t> pids;
    for (size_t i = 0; i < n; ++i) {
        int in_fd = STDIN_FILENO;
        int out_fd = STDOUT_FILENO;
        if (i > 0) in_fd = pipes[2*(i-1)];
        if (i + 1 < n) out_fd = pipes[2*i+1];

        pid_t pid = fork();
        if (pid < 0) { perror("fork"); }
        else if (pid == 0) {
            // child: close unused pipe fds
            for (size_t j = 0; j + 1 < n; ++j) {
                close(pipes[2*j]); close(pipes[2*j+1]);
            }
            // run command
            run_child_command(pipeline[i], in_fd, out_fd);
            // never returns
        } else {
            pids.push_back(pid);
            // parent continues
        }
    }

    // parent: close all pipe fds
    for (size_t j = 0; j + 1 < n; ++j) {
        close(pipes[2*j]); close(pipes[2*j+1]);
    }

    // wait for children or not depending on background flag
    bool background = pipeline.back().background;
    if (!background) {
        for (pid_t pid : pids) {
            int status; waitpid(pid, &status, 0);
        }
    } else {
        std::cout << "[bg] pids:";
        for (pid_t pid : pids) std::cout << " " << pid;
        std::cout << std::endl;
    }
}


// FILE: src/utils.cpp
#include "../include/utils.hpp"

// nothing here for now; trim is inline in header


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


// FILE: Makefile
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


// FILE: README.md
# mysh — Minimal C++ Unix-like Shell

This repository contains a minimal Unix-like shell implemented in C++ (modular, multi-file). The implementation focuses on core systems concepts: process creation, exec, pipes, redirection, and signal handling.

## Features (base + implemented expansions)
- Prompt & REPL loop
- External command execution using `fork()` + `execvp()`
- Builtins: `cd`, `exit` (executed in the shell process)
- I/O redirection: `<` and `>`
- **Append redirection**: `>>` (implemented)
- **Multi-stage pipelines**: `cmd1 | cmd2 | cmd3` (implemented)
- Background execution using `&` (applies to whole pipeline)
- Basic signal handling: shell ignores `Ctrl+C` while children get default behaviour

## Project structure
```
mysh/
  include/         # headers (parser, executor, builtins, signals, utils)
  src/             # implementation files
  Makefile
  README.md
```

## Build
```bash
make
```

## Run
```bash
./mysh
```

## Usage examples
```
mysh> ls -l | grep ".cpp" | wc -l
mysh> cat file.txt > out.txt
mysh> echo "hello" >> out.txt
mysh> sleep 5 &
mysh> cd src
mysh> exit
```

## Limitations
- No advanced quoting or escaping support (tokens split on whitespace)
- Builtins inside a pipeline are not supported (e.g., `cd | grep` won't work)
- No job table or `fg`/`bg` builtins beyond basic background execution
- No command history or readline integration
- Error checking is minimal for clarity; production code should be more robust

## Next improvements (resume-worthy)
- Add command history & line-editing (readline integration)
- Support builtins inside pipelines by running them in subshells or handling specially
- Implement robust quoting and escaping, variable expansion (`$VAR`)
- Job control: `jobs`, `fg`, `bg`, process groups and terminal control
- Tab completion and command aliases

## Notes
This project is intended for learning and interview demonstration. Read the code in `src/` to see how pipes and redirections are implemented using low-level POSIX APIs.


// End of archive
