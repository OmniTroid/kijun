// expect: ill-formed
// [namespace.udecl]/1, /8: the lookup for each using-declarator finds the class A::g and the function A::g;
// the class, discarded by [basic.lookup.general]/4, is "merely ignored when checking for ambiguity", so both
// using-declarators name it (the function is hidden by D::g(int), /11)
struct A { struct g {}; int g(int) { return 1; } };
struct B : A {};
struct D : B { using A::g; using B::g; int g(int) { return 2; } };
int main() { return 0; }
