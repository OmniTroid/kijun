// [class.copy.ctor]/6, /8, /10, [class.union.anon]/1, [class.mem.general]/4 (S91; docs/UNCLEAR.md): a class with an anonymous
// union member, copied and moved. No copy or move constructor is declared for an anonymous union (/6, /8), so by the letter
// overload resolution "as applied to find M's corresponding constructor" for the anonymous union member finds no usable
// candidate, and /10 would delete both of the class's defaulted constructors; kijun reads /10 for its members, variant
// members of the class, whose copy and move constructors here are trivial: runs.
// clang++ -std=c++2c -pedantic-errors -O0/-O2 (21.1.8): accepted, exit 0. g++ (16.2.0): accepted, exit 0.
struct S { union { int i; float f; }; S() : i(3) {} };
int main() { S a; S b = a; S c = static_cast<S&&>(a); return b.i + c.i - 6; }
