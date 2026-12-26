// expect: exit 0
// [namespace.udecl]/10: functions of one signature from two namespaces, named by two using-declarations
// of one scope, are both functions, so they do not conflict; a call that selects neither is fine
namespace A { int f(int) { return 1; } }
namespace B { int f(int) { return 2; } int f(char) { return 3; } }
using A::f;
using B::f;
int main() { return f('c') == 3 ? 0 : 1; }
