// [class.copy.assign]/7, [class.mem.general]/4 (S91; docs/UNCLEAR.md): the same for the move assignment operator: `m`'s move
// assignment operator is not trivial, so the defaulted move assignment operator of `S` is deleted and ignored; the copy
// assignment operator is deleted by `n`: ill-formed (tests/run/ill-implicit-move-assign-anonymous-union.cpp).
// clang++ -std=c++2c -pedantic-errors (21.1.8): rejected, "object of type 'S' cannot be assigned because its copy assignment
// operator is implicitly deleted". g++ (16.2.0): rejected, "use of deleted function 'S& S::operator=(S&&)'".
struct M { int v; M& operator=(const M&) = default; M& operator=(M&& o) { v = o.v; return *this; } };
struct N { int w; N& operator=(const N&) = delete; N& operator=(N&&) = default; };
struct S { N n; union { M m; int i; }; };
int main() { S a{}, b{}; a = static_cast<S&&>(b); return 0; }
