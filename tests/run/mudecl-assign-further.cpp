// expect: exit 0
// [class.copy.assign]/12, [namespace.udecl]/11: E's implicit copy assignment operator assigns its D subobject by
// D's (exact, better than B's named by D's using-declarator); F's using-declarator names D's operators and,
// through D's using-declarator, B's
extern "C" int putchar(int);
struct B { int v = 0; B& operator=(int x) { v = x; putchar('i'); return *this; } };
struct D : B { using B::operator=; int w = 0; D& operator=(const D& o) { v = o.v; w = o.w; putchar('d'); return *this; } };
struct E : D { int u = 0; };
struct F : D { using D::operator=; int u = 0; };
int main() {
  E e1, e2; e2.v = 1; e2.w = 2; e2.u = 3;
  e1 = e2;
  if (e1.v != 1 || e1.w != 2 || e1.u != 3) return 1;
  F f; f.u = 4;
  f = 5;
  if (f.v != 5 || f.u != 4) return 2;
  D d; d.v = 6; d.w = 7;
  f = d;
  if (f.v != 6 || f.w != 7 || f.u != 4) return 3;
  B b; b.v = 8;
  f = b;
  if (f.v != 8 || f.w != 7) return 4;
  putchar('\n');
  return 0;
}
