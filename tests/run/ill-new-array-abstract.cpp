// expect: ill-formed
// [expr.new]/1 (S64): the allocated type shall not be an array of an abstract class type
struct S { virtual void f() = 0; };
int main() { S* p = new S[2]; delete[] p; return 0; }
