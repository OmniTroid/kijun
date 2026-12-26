// expect: exit 0
// [over.match.oper]/3, [namespace.udecl]/12: the assignment operators named by two using-declarators, each
// converting *this to its own base class subobject, the second at an offset
struct B1 { int a = 0; B1& operator=(int x) { a = x; return *this; } };
struct B2 { int b = 0; B2& operator=(double x) { b = (int)x + 1; return *this; } };
struct D : B1, B2 { using B1::operator=; using B2::operator=; };
int main() {
  D d;
  d = 3;
  if (d.a != 3 || d.b != 0) return 1;
  d = 4.0;
  if (d.a != 3 || d.b != 5) return 2;
  B1 x; x.a = 8;
  B2 y; y.b = 9;
  d = x;
  d = y;
  if (d.a != 8 || d.b != 9) return 3;
  B2& r = (d = y);
  if (&r != static_cast<B2*>(&d)) return 4;
  return 0;
}
