// expect: ill-formed
// [class.mem.general]/20: a member of incomplete array type
struct S { int n; int a[]; }; int main() { S s{}; return s.n; }
