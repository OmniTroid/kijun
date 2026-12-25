// expect: ill-formed
// [class.mem.general]/8: a member declared twice
struct S { int a; long a; }; int main() { return 0; }
