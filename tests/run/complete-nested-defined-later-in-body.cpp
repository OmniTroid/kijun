// expect: exit 8
// [class.mem.general]/7, /8: a member function body is a complete-class context, parsed once the
// class is complete, so a nested class defined after the function is complete in it.
struct O { struct I; int f() { return sizeof(I); } struct I { int a, b; }; };
int main() { O o; return o.f(); }
