// expect: ill-formed
// [namespace.udecl]/10, note: functions of one signature named by two using-declarations make the call
// that selects them ambiguous ([over.match.best]/3)
namespace A { int f(int) { return 1; } }
namespace B { int f(int) { return 2; } }
using A::f;
using B::f;
int main() { return f(1); }
