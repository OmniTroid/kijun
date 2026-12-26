// expect: exit 0
// [class.copy.assign]/7, [namespace.udecl]/11: D's implicit copy assignment operator is defined as deleted
// (a const member), and B's copy assignment operator, named by the using-declarator, still assigns from a B
struct B { int v = 0; };
struct D : B { using B::operator=; const int w = 1; };
int main() {
  D d;
  B b; b.v = 4;
  d = b;
  return d.v + d.w == 5 ? 0 : 1;
}
