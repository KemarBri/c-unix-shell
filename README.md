# Custom Unix Shell (`shell_prj`)

A lightweight, POSIX-compliant Unix command-line shell written in C from scratch. Built to explore process lifecycle management, inter-process communication (IPC), and file descriptor manipulation using Linux system calls.

## Features
* **Interactive REPL Loop:** Reads and parses user input dynamically via `getline()` and `strtok()`, handling `EOF` (`Ctrl+D`) gracefully.
* **Built-in Commands:** Supports `cd` (defaults to `$HOME` when called without arguments) and `stop` to terminate the shell session cleanly.
* **External Process Execution:** Spawns child processes and executes system binaries using `fork()`, `execvp()`, and `wait()`.
* **Multi-Stage Pipelines (`|`):** Supports arbitrary command chains (`cmd1 | cmd2 | cmd3`) using `pipe()` and `dup2()` to connect `stdout` to `stdin` across concurrent processes.
* **File I/O Redirection (`<`, `>`):** Redirects standard input and output to files via `open()` and `dup2()`, seamlessly combining with multi-pipe chains.
* **Pre-Fork Syntax Validation:** Validates pipe placement, redirection targets, and empty command segments before forking to prevent file descriptor leaks and zombie processes.

## Build & Run

### Prerequisites
* GCC or Clang
* Linux / WSL / macOS (POSIX environment)

### Compilation
```bash
make
./shell_prj
```

To remove compiled binaries:
```bash
make clean
```

## Example Usage
```text
shell_prj>> ls -la
shell_prj>> cd /tmp
shell_prj>> cat < shell_prj.c | grep int | wc -l > line_count.txt
shell_prj>> cat line_count.txt
shell_prj>> stop
```

## Architecture Overview
* **`parse_line()`**: Tokenizes raw input lines in-place into null-terminated argument vectors (`argv`).
* **`find_pipe()`**: Splits command lines on `|` into independent command segments while catching malformed pipe syntax upfront.
* **`find_redirection()`**: Extracts `<` and `>` file targets for each pipeline stage and shifts remaining command arguments in-place.
* **Execution Engine (`main`)**: Coordinates pipe creation (`pipe_to_next`, `pipe_from_prev`), forks concurrent child processes, closes unused file descriptors in both parent and child branches to ensure proper `EOF` signaling, and reaps all children via `wait()`.
