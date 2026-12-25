// expect: exit 3
// [class.pre]/1: a class is a distinct type. The local class L in a member function body, parsed
// once A is complete ([class.mem.general]/11), and M are different classes: in the reference, a
// class in a stored body was identified by its position in the copied tokens of the body, which
// here equalled M's position in the translation unit, so M was called a redefinition.
struct A {
  int f() { struct L { int v; }; L l{3}; return l.v; }
};
int main() { A a; return a.f(); }
struct M { int v; }; M m; int h() { return 0; }
