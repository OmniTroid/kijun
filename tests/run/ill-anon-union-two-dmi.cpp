// expect: ill-formed
// [class.union.anon]/4: at most one variant member of a union has a default member initializer
struct S { union { int a = 1; int b = 2; }; }; int main() { return 0; }
