// expect: ill-formed
// [temp.variadic]/5: a pack expansion outside a template
struct B { int b; }; struct D : B... { int d; }; int main() { return 0; }
