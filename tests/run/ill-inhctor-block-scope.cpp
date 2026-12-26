// expect: ill-formed
// [namespace.udecl]/7, [class.qual]/1: the same at block scope
struct B { B(int) { } };
int main() { using B::B; return 0; }
