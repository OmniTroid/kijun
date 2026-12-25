// expect: exit 0
// [class.copy.assign]/12: the implicitly defined copy and move assignment operators of a derived
// class assign the base class subobject first, by the operator overload resolution selects from
// an lvalue or an xvalue of the base ([class.copy.assign]/7); a defaulted one does the same
extern "C" int putchar(int);
struct B {
  int v = 0;
  B& operator=(const B& o) { v = o.v; putchar('c'); return *this; }
};
struct D : B { char m = 'x'; };
struct E : B { E& operator=(const E&) = default; int w = 0; };
struct F : D { };
D make() { D d; d.v = 5; return d; }
int main() {
  D a, b;
  b.v = 3;
  a = b;               // copy: c
  if (a.v != 3) return 1;
  a = make();          // move: the base's copy assignment binds the xvalue, c
  if (a.v != 5) return 2;
  E e, f;
  f.v = 7;
  e = f;               // c
  F g, h;
  h.v = 9;
  g = h;               // through D's: c
  putchar('\n');
  return e.v + g.v - 16;
}
