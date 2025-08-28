
// FILE: src/executor.cpp
#include "../include/executor.hpp"
#include "../include/utils.hpp"
#include "../include/builtins.hpp" 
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
