// expect: ill-formed
// [class.mem.general]/17: a pure-specifier only in the declaration of a virtual function
struct A { ~A() = 0; };
int main() { return 0; }
