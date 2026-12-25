// expect: exit 12
// [class.nest]/2: a nested class declared in its class and defined outside it; complete in a
// member function defined after that definition.
struct O { struct I; int f(); };
struct O::I { int a[3]; };
int O::f() { return sizeof(I); }
int main() { O o; return o.f(); }
