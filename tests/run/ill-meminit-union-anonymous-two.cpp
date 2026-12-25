// expect: ill-formed
// [class.base.init]/10: in a constructor of a union, a member of its anonymous union member and
// another member of the union are both variant members of the union ([class.union.anon]/4)
union U { union { int a; int b; }; int c; U() : a(1), c(2) {} };
int main() { U u; return u.c; }
