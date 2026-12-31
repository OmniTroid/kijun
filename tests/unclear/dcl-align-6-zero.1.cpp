// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors dcl-align-6-zero.1.cpp -o a.out && ./a.out; echo $? (and g++)
// Observed with clang version 21.1.8: rejected ("'alignas' must be specified on definition if it is specified on any declaration"); g++ (GCC)
// 16.2.0: accepted with a warning, exit 0, 2026-12-31. kijun: exit 0 (alignas(0) alone has no effect and counts as absent, [I]).
struct alignas(0) T;
struct T { int v; };
int main() { return sizeof(T) - 4; }
