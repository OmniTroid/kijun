// expect: ill-formed
// [namespace.udecl]/8: A::f is named by two using-declarators that inhabit D's scope, through two different
// base classes (the example's `using D2::i;` after `using D1::i;`, for a member function)
struct A { int f(int) { return 1; } };
struct C1 : A { };
struct C2 : A { };
struct D : C1, C2 { using C1::f; using C2::f; };
int main() { return 0; }
