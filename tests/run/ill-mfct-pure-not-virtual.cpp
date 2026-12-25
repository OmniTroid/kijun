// expect: ill-formed
// [class.mem.general]/17: a pure-specifier is used only in the declaration of a virtual function.
struct X { int f() = 0; };
int main() { return 0; }
