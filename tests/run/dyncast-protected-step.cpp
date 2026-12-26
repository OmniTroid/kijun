// expect: exit 0
// [expr.dynamic.cast]/9: from a protected base class subobject the first step fails (not public), and so
// does the second (not a public base class subobject of the most derived object); a subobject public in
// a private base class of the most derived object is found by the first step
extern "C" int putchar(int);
struct A { virtual ~A() {} };
struct C : protected A { A* a() { return this; } };
struct Q { virtual ~Q() {} };
struct M : C, Q { };
struct PC : public A { };
struct PM : private PC { A* a() { return this; } PC* c() { return this; } };
int main() {
  M m; A* ap = m.a();
  putchar(dynamic_cast<C*>(ap) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<Q*>(ap) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<M*>(ap) == nullptr ? 'y' : 'n');
  PM pm; A* pa = pm.a();
  putchar(dynamic_cast<PC*>(pa) == pm.c() ? 'y' : 'n');
  putchar(dynamic_cast<PM*>(pa) == nullptr ? 'y' : 'n');
  putchar('\n'); return 0;
}
