// expect: ill-formed
// [class.copy.ctor]/10: the implicit copy constructor of a class with a member that cannot be copied is deleted
struct M { M() {} M(const M&) = delete; }; struct S { M m; }; int main() { S a; S b = a; return 0; }
