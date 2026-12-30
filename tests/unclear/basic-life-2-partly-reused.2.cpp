// Probe of docs/UNCLEAR.md (S69). Run: clang++ -std=c++2c -pedantic-errors basic-life-2-partly-reused.2.cpp -o a.out && ./a.out; echo $? (and the same with g++)
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30:
// clang++: accepted, exit 1
// g++: accepted, exit 1
// kijun: not in the reference yet (the readings differ)
#include <new>
int main() { int buf[2] = {1, 2}; new (buf + 1) int[1]{5}; int r = buf[0]; new (&buf) int[2]{1, 2}; return r; }
