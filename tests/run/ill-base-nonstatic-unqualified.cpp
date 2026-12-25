// expect: ill-formed
// [expr.prim.id.general]/4: a non-static member of a base named in a static member function
struct A { int x; }; struct B : A { static int f() { return x; } }; int main() { return B::f(); }
