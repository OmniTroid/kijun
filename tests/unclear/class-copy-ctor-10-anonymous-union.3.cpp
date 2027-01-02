// [class.copy.ctor]/10, [class.mem.general]/4 (S91; docs/UNCLEAR.md): as probe 2, with an rvalue reference member, which
// deletes the copy constructor, so no constructor can move `a`: ill-formed (tests/run/ill-implicit-move-anonymous-union-rvalue-member.cpp).
// clang++ -std=c++2c -pedantic-errors (21.1.8): rejected, "call to implicitly-deleted copy constructor of 'S'".
// g++ (16.2.0): rejected, "use of deleted function 'S::S(S&&)'".
struct M { int v; M() = default; M(const M&) = default; M(M&& o) : v(o.v) {} };
struct S { int&& r; union { M m; int i; }; };
int main() { int x = 1; S a{static_cast<int&&>(x)}; S b = static_cast<S&&>(a); return b.r - 1; }
