// expect: exit 5
// [basic.scope.param]/1: the expressions of a ctor-initializer are in the function parameter scope;
// [class.base.init]/2: the mem-initializer-id is looked up in the class, not among the parameters.
struct S { int m; S(int m) : m(m + 1) { int k = m; m = k; } };
int main() { S s(4); return s.m; }
