// expect: ill-formed
// [class.union.general]/4: a union has no base classes
struct A { int a; }; union U : A { int i; }; int main() { return 0; }
