// expect: ill-formed
// [class.copy.assign]/7, [class.mem.general]/4 (S91): the anonymous union member's variant member `m` has a move assignment
// operator that is not trivial, so the defaulted move assignment operator of `S` is deleted and no candidate; its copy
// assignment operator is deleted by `n`
struct M { int v; M& operator=(const M&) = default; M& operator=(M&& o) { v = o.v; return *this; } };
struct N { int w; N& operator=(const N&) = delete; N& operator=(N&&) = default; };
struct S { N n; union { M m; int i; }; };
int main() { S a{}, b{}; a = static_cast<S&&>(b); return 0; }
