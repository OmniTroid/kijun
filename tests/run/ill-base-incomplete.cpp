// expect: ill-formed
// [class.derived.general]/2: a base class is complete
struct B; struct D : B { int d; }; struct B { int b; }; int main() { return 0; }
