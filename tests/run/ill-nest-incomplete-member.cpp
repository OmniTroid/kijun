// expect: ill-formed
// [class.mem.general]/20, /11: a member of a nested class type declared but not yet defined
struct A { struct B; B b; struct B { int x; }; }; int main() { return 0; }
