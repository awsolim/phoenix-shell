# Phoenix Shell — C / POSIX process-control project

A small Unix-like command interpreter developed as a systems-programming portfolio project, adapted from my own CMPUT 379 coursework implementation. It demonstrates POSIX process creation, foreground/background jobs, process groups, signal handling, pipes, and redirection. It is **not intended to replace a production shell**.

## Features

- Built-ins: `pwd`, `cd`, `jobs`, `bg`, `fg`, and `exit`.
- External commands with inherited environment and `PATH` lookup (`execvp`).
- Input (`<`) and output (`>`) redirection.
- Single `|` pipeline connecting two external commands.
- Background execution with `&`, plus basic foreground/background job management.
- Ctrl-C/Ctrl-Z signal forwarding to a foreground process group.

## Build and smoke test

```sh
make
make test
./phoenixshell
```

Linux is recommended. Test the interactive job-control features under a real terminal rather than by redirecting standard input.

## Example

```text
phoenixshell$ pwd
phoenixshell$ cd /tmp
phoenixshell$ /bin/echo hello
phoenixshell$ /bin/echo data > output.txt
phoenixshell$ /bin/cat < output.txt
phoenixshell$ /bin/echo hello | /usr/bin/wc -c
```

## Architecture

`src/phoenixshell.c` contains a parser, a linked-list process table, built-ins, process launching, two-stage pipeline creation, and signal handlers. Foreground jobs use `waitpid(..., WUNTRACED)`; background job status is tracked through `SIGCHLD`.

## Limitations and future work

- The intentionally small parser is **not** a POSIX shell grammar: no variable expansion, globbing, command substitution, multi-stage pipelines, or comprehensive quoting/escaping.
- Input and argument counts are fixed-size; very long commands are not supported.
- The job-control and `SIGCHLD` handling derive from a coursework implementation. They have not been independently validated against all races and terminal-control edge cases. In particular, the signal handler calls operations that are not async-signal-safe; production code should defer complex job-table updates to the main loop.
- A single pipeline is supported; job tracking is primarily oriented around individual external commands.
- The included automated smoke test covers only basic noninteractive operations, not interactive signal/job-control behaviour.

## Origin and permissions

Originally developed by Amr Soliman in CMPUT 379 (Fall 2026). The supplied course starter had a 25-line `strtok` tokenizer and empty `main` skeleton. Those original source bodies are **not included** in this public adaptation. See [PROVENANCE.md](PROVENANCE.md) for details. This repository includes no GitHub Classroom metadata, grading artifacts, or private Git history.

No open-source license is granted here.
