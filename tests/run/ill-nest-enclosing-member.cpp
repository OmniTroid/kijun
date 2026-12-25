// expect: ill-formed
// [class.nest]/1 (example), [expr.prim.id.general]/4: a non-static member of the enclosing class named without an object
struct enclose { int x; struct inner { void f(int i) { x = i; } }; }; int main() { return 0; }
