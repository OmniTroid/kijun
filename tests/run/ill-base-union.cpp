// expect: ill-formed
// [class.union.general]/4: a union is not a base class
union U { int i; }; struct D : U { int d; }; int main() { return 0; }
