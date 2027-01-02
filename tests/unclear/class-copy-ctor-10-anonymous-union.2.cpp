// [class.copy.ctor]/10, [class.mem.general]/4 (S91; docs/UNCLEAR.md): the member `m` of the anonymous union member is a
// variant member of `S` whose selected move constructor is not trivial, so the defaulted move constructor of `S` is deleted
// (and ignored, /10's note), and its copy constructor copies; kijun: runs, exit 0, `M(M&&)` not called
// (tests/run/implicit-move-anonymous-union.cpp).
// clang++ -std=c++2c -pedantic-errors -O0/-O2 (21.1.8): accepted, exit 0, nothing printed. g++ (16.2.0): the same.
extern "C" int putchar(int);
struct M { int v; M() = default; M(const M&) = default; M(M&& o) : v(o.v) { putchar(77); } };
struct S { union { M m; int i; }; S() : i(3) {} };
int main() { S a; S b = static_cast<S&&>(a); return b.i - 3; }
