# Parallel Gaussian Blur

## Project Overview

A multithreaded Gaussian blur implementation in C using POSIX threads, atomic operations, and barriers to improve image processing performance.

## Features

- Two-pass Gaussian blur (horizontal and vertical)
- Configurable thread count (1–4)
- Thread synchronization using barriers and atomic operations
- 24-bit BMP image processing
- Execution time measurement

## How It Works

The program applies a Gaussian blur by calculating a weighted average of neighboring pixel values. The blur is separated into two passes: horizontal and vertical. During the horizontal pass, threads dynamically claim which rows they will work on using an atomic counter. A barrier is needed to ensure all threads finish the horizontal pass before beginning the vertical pass, where threads process columns in the same manner. For repeated blur passes, the input and output buffers are swapped to avoid unnecessary memory copying.

## Performance Benchmarks

| Threads | Execution Time (s) | Speedup |
|---------|-------------------:|--------:|
| 1       | 0.157689           | 1.00x   |
| 2       | 0.087992           | 1.79x   |
| 3       | 0.099879           | 1.58x   |
| 4       | 0.081701           | 1.93x   |

In this sample benchmark, using four threads reduced execution time by approximately 48.2% compared to one thread.

Execution time measures thread creation, computation, and completion, excluding file I/O.

## Example Results

| Original Image | Blurred Image |
|:--------------:|:-------------:|
| ![Original](examples/image.bmp) | ![Blurred](examples/output.bmp) |

## Build and Usage

### Requirements

- Linux environment
- GCC
- POSIX threads

### Compilation

```bash
gcc -O2 blur.c -o blur -pthread
```

### Usage

```bash
./blur <input.bmp> <output.bmp> <blur_factor> <threads>
```

Example:

```bash
./blur examples/image.bmp output.bmp 7 4
```

The blur factor determines how many times the two-pass Gaussian blur is applied.

## Acknowledgements

This project was completed as part of CSC 2050: System Software Mechanics at Cal Poly SLO during Fall 2026. However, all code was written by me.
