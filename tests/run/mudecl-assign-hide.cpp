// expect: exit 0
// [namespace.udecl]/11: D::operator=(int), declared before or after the using-declarator, hides
// B::operator=(int), which considered as a member of D corresponds to it; B's copy assignment operator stays
struct B { int v = 0; B& operator=(int x) { v = x; return *this; } };
struct D1 : B { using B::operator=; D1& operator=(int x) { v = 10 + x; return *this; } };
struct D2 : B { D2& operator=(int x) { v = 20 + x; return *this; } using B::operator=; };
int main() {
  D1 a; a = 1;
  D2 b; b = 1;
  if (a.v != 11 || b.v != 21) return 1;
  B x; x = 5;
  a = x;
  if (a.v != 5) return 2;
  return 0;
}
