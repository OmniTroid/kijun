// expect: ill-formed
// [class.mem.general]/8: in a class, a member class hidden by a data member defined again
struct S { struct x {}; int x; struct x {}; };
int main() { return 0; }
