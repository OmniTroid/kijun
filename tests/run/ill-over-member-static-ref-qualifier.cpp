// expect: ill-formed
// [dcl.fct]/11: a function type with a ref-qualifier is only that of a non-static member function.
struct X { static int f() & { return 1; } };
int main() { return 0; }
