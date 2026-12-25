// expect: ill-formed
// [class.mem.general]/8: a static and a non-static data member of one name
struct S { int n; static int n; }; int main() { return 0; }
