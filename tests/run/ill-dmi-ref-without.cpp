// expect: ill-formed
// [class.default.ctor]/2: a reference member without a default member initializer
int g; struct S { int& r; int a = 1; }; int main() { S s; return s.a; }
