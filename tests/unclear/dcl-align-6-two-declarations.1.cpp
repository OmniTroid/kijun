// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors dcl-align-6-two-declarations.1.cpp -o a.out && ./a.out; echo $?
// Observed with clang version 21.1.8: rejected ("redeclaration has different alignment requirement (16 vs 8)"); g++ (GCC) 16.2.0: accepted,
// exit 0, 2026-12-31. kijun: exit 0 ([dcl.align]/6 relates declarations only to a definition).
struct alignas(8) S;
struct alignas(16) S;
int main() { return 0; }
