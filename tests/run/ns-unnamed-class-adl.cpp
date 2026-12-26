// expect: exit 3
// [basic.lookup.argdep]/4: a class of an unnamed namespace has that namespace as its associated
// namespace, which argument-dependent lookup searches from f's name in N
namespace { struct S { int v = 3; }; int f(S s) { return s.v; } }
namespace N { int g() { S s; return f(s); } }
int main() { return N::g(); }
