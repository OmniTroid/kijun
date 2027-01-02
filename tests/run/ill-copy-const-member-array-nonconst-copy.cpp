// expect: ill-formed
// [class.copy.ctor]/7, /10 (S91): the same for an array of const elements of such a class
struct M { int v = 1; M() {} M(M& o) : v(o.v) {} };
struct S { const M m[2]; S() {} };
int main() { S a; S b = a; return b.m[1].v - 1; }
