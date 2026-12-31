// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors dcl-align-6-zero.2.cpp -o a.out && ./a.out; echo $? (and g++)
// Observed with clang version 21.1.8: accepted, exit 0; g++ (GCC) 16.2.0: accepted with a warning ("type attributes ignored after type is
// already defined"), exit 0, 2026-12-31. kijun: exit 0.
struct alignas(8) T { int v; };
struct alignas(0) T;
int main() { return sizeof(T) - 8; }
