// Probe of docs/UNCLEAR.md (S79). Run: clang++ -std=c++2c -pedantic-errors stmt-pre-4-condition-typedef-array.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed with clang version 21.1.8, 2026-12-31: rejected, "an array type is not allowed here"; g++ (GCC) 16.2.0: accepted, exit 2.
// kijun: not in the reference yet ("a condition-declaration of an array type through a typedef-name").
typedef int A[2];
int main() { if (A a = {1, 2}) return a[1]; return 0; }
