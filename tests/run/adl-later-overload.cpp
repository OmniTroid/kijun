// expect: exit 1
// [basic.lookup.argdep]/4: the search in an associated namespace is from the point of the call: N::f(S,
// int) declared after g is not a candidate there, so g calls N::f(S, double)
namespace N { struct S { }; int f(S, double) { return 1; } }
int g() { N::S s; return f(s, 0); }
namespace N { int f(S, int) { return 2; } }
int main() { return g(); }
