// expect: exit 9
// [namespace.def.general]/2, [basic.link]/8: a function declared in one part of N and defined in
// another is one function; a call between them finds the declaration
namespace N { int f(int); }
namespace N { int g() { return f(4); } }
namespace N { int f(int x) { return x + 5; } }
int main() { return N::g(); }
