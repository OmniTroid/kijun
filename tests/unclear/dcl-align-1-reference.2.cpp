// Probe of docs/UNCLEAR.md (S77). Run: clang++ -std=c++2c -pedantic-errors dcl-align-1-reference.2.cpp -o a.out && ./a.out; echo $? (and g++)
// Observed with clang version 21.1.8: rejected ("requested alignment is less than minimum alignment of 8 for type 'int &'"); g++ (GCC) 16.2.0:
// accepted, exit 0, 2026-12-31. kijun: not in the reference yet (an alignment-specifier applied to a variable of reference type).
int g = 1;
alignas(1) int& r = g;
int main() { return r - 1; }
