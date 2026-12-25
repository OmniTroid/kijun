// expect: ill-formed
// [class.base.init]/10: a constructor of a union that initializes two of its members
union U { int a; char b; U() : a(1), b(2) {} };
int main() { U u; return u.a; }
