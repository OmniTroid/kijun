// expect: ill-formed
// [dcl.init.list]/3.1: the associated elements of the designated members, the base class subobjects
// C then A, are not in non-decreasing element order
struct A { int x; int y; int z; };
struct C { int p; int q; };
struct D : A, C { };
int main() { D h{.p = 2, .y = 1}; return 0; }
