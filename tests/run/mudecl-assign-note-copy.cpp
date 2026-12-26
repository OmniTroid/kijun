// expect: exit 0
// [class.copy.assign]/8 (note), [namespace.udecl]/4 (note), /11: B::operator=(const D&) would be a copy
// assignment operator if declared as a member of D, and the using-declarator does not suppress D's implicit
// one; considered as a member of D it corresponds to D's implicit D::operator=(const D&), so the
// using-declarator does not name it, and d = e calls D's (memberwise: B's implicit copy assignment operator,
// then w)
struct D;
struct B {
  int v = 0;
  B& operator=(const D&) { v = 99; return *this; }
};
struct D : B { using B::operator=; int w = 0; };
int main() {
  D d, e;
  e.v = 1; e.w = 2;
  d = e;
  if (d.v != 1 || d.w != 2) return 1;
  B b; b.v = 3;
  d = b;
  return d.v == 3 && d.w == 2 ? 0 : 2;
}
