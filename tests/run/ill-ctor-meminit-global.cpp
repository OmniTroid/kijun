// expect: ill-formed
// [class.base.init]/2: the lookup of the mem-initializer-id `g` finds the variable of the namespace
// scope, which is not a non-static data member of the constructor's class
int g;
struct S { int a; S() : g(1), a(2) {} };
int main() { S s; return s.a; }
