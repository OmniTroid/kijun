// expect: ill-formed
// [class.union.anon]/4: at most one variant member has a default member initializer
union U { int a = 1; int b = 2; }; int main() { return 0; }
