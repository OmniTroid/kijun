// expect: ill-formed
// [expr.delete]/1 (S64): an operand of class type is converted by a conversion function, which the class does not declare
struct S { };
int main() { S s; delete[] s; return 0; }
