// expect: ill-formed
// [class.mem.general]/20: a member of the class being defined
struct S { int a; S s; }; int main() { return 0; }
