// expect: exit 0
// [expr.dynamic.cast] in a namespace-scope initializer (dynamic initialization, MODEL.md 14 [I]), as an
// operand of ?: ([expr.cond]/7: the composite pointer type A*), as a function argument selecting an
// overload ([over.ics.rank]: B* exactly, void* for void*), and in a condition ([conv.bool])
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct B : A { };
struct C : A { };
B b;
A* pa = dynamic_cast<A*>(&b);
B* pb = dynamic_cast<B*>(pa);
C* pc = dynamic_cast<C*>(pa);
void* pv = dynamic_cast<void*>(pa);
void g(B*) { putchar('b'); }
void g(A*) { putchar('a'); }
void g(void*) { putchar('v'); }
int main() {
  putchar(pb == &b ? 'y' : 'n'); putchar(pc == nullptr ? 'y' : 'n'); putchar(pv == &b ? 'y' : 'n');
  bool t = true;
  A* x = t ? dynamic_cast<A*>(pb) : dynamic_cast<C*>(pa);
  putchar(x == pa ? 'y' : 'n');
  g(dynamic_cast<B*>(pa)); g(dynamic_cast<void*>(pa)); g(dynamic_cast<A*>(pb));
  if (dynamic_cast<B*>(pa) != nullptr) putchar('Y');
  if (dynamic_cast<C*>(pa)) putchar('N'); else putchar('Y');
  putchar(!dynamic_cast<C*>(pa) ? 'Y' : 'N');
  putchar('\n'); return 0;
}
