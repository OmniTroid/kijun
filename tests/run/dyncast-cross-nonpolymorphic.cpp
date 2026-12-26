// expect: exit 0
// [expr.dynamic.cast]/9: a crosscast to a base class that is not polymorphic (only the operand's class must be,
// /5), a downcast through a virtual base class, and a crosscast that fails
extern "C" int putchar(int);
struct A { virtual ~A() {} int a = 1; };
struct P { int p = 7; };
struct M : A, P { int m = 3; };
struct V { virtual ~V() {} };
struct W : virtual V { int w = 5; };
int main() { M m; A* a = &m; P* p = dynamic_cast<P*>(a); putchar('0' + p->p); putchar(p == static_cast<P*>(&m) ? 'y' : 'n');
  W w; V* v = &w; putchar('0' + dynamic_cast<W*>(v)->w); A x; putchar(dynamic_cast<P*>(&x) == nullptr ? 'y' : 'n'); putchar('\n'); return 0; }
