# MySH: Linux Shell in C++

This repository contains a minimal Linux-like shell implemented in C++ (modular, multi-file). The implementation focuses on core systems concepts: process creation, exec, pipes, redirection, and signal handling.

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



## Notes
This project is intended for learning and interview demonstration. Read the code in `src/` to see how pipes and redirections are implemented using low-level POSIX APIs.
