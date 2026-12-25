// expect: exit 0
// [class.base.init]/9, [class.copy.ctor]/15, [class.copy.assign]/12: the implicitly defined special
// member functions of a derived class initialize, copy and assign its base class subobject first,
// by the base's own; [class.access.base]/5: protected ones of the base are accessible to them, and
// to the constructors of the derived class ([I] [class.protected]/1)
extern "C" int putchar(int);
struct B {
  int v = 1;
protected:
  B() { putchar('b'); }
  B(int x) : v(x) { putchar('i'); }
  B(const B& o) : v(o.v + 10) { putchar('c'); }
  B& operator=(const B& o) { v = o.v + 100; putchar('='); return *this; }
};
struct D : B {
  int w = 2;
};
struct P : private B {             // a private base: its members are private members of P
  P() : B(5) {}
  int get() const { return v; }
};
int main() {
  D a;                             // b
  D b2 = a;                        // c
  if (b2.v != 11) return 1;
  a.v = 3;
  b2 = a;                          // =
  if (b2.v != 103 || b2.w != 2) return 2;
  P p;                             // i
  if (p.get() != 5) return 3;
  putchar('\n');
  return 0;
}
