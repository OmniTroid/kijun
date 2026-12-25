// expect: ill-formed
// [dcl.init.list]/3.1: the associated element of a member of the base class, the base, comes first
struct A { int x; }; struct B : A { int q; }; int main() { B f{.q = 3, .x = 1}; return f.q; }
