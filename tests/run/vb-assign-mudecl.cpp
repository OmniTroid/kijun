// expect: exit 0
// [namespace.udecl]/12, [conv.ptr]/3: *this converted to a virtual base class subobject for V's operator; D2's
// implicit copy assignment operator (exact) wins over V's named through A's using-declarator and assigns V as
// the policy says ([class.copy.assign]/12; --vbase-assign)
extern "C" int putchar(int);
struct V { int v = 0; V& operator=(int x) { v = x; return *this; } V& operator=(const V& o) { v = o.v; putchar('v'); return *this; } };
struct A : virtual V { using V::operator=; int a = 1; };
struct B : virtual V { int b = 2; };
struct D2 : A, B { using A::operator=; };
int main() {
  A x;
  x = 5;
  if (x.v != 5) return 1;
  D2 d, e;
  d = 6;
  if (d.v != 6) return 2;
  e = d;
  putchar('\n');
  if (e.v != 6) return 3;
  V w; w.v = 9;
  d = w;
  putchar('\n');
  return d.v == 9 ? 0 : 4;
}
