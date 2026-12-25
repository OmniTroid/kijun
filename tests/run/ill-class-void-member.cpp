// expect: ill-formed
// [class.mem.general]/20: a member of type void
struct S { void v; }; int main() { return 0; }
