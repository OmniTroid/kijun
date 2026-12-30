// expect: ill-formed
// [expr.new]/8, /1 (S64): a bound of class type is converted by a conversion function, which the class does not declare
struct S { int v; };
int main() { S s{2}; int* p = new int[s]; delete[] p; return 0; }
