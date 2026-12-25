// expect: ill-formed
// [class.default.ctor]/1: a user-declared constructor suppresses the implicit default constructor
struct S { S(int) {} }; int main() { S s; return 0; }
