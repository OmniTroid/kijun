// expect: exit 0
// [expr.dynamic.cast]/9, the second step: crosscasts between the bases A and B of D; to the private base
// P the cast fails (not public); from the private base subobject P every cast to a class fails (not a
// public base class subobject of D), and to void* it gives the most derived object (/8)
extern "C" int putchar(int);
struct A { virtual ~A() {} int a = 1; };
struct B { virtual ~B() {} int b = 2; };
struct P { virtual ~P() {} int p = 3; };
struct D : A, B, private P { int d = 4; P* pp() { return this; } };
int main() {
  D d; A* ap = &d;
  B* bp = dynamic_cast<B*>(ap); putchar(bp == static_cast<B*>(&d) ? 'y' : 'n');
  putchar(dynamic_cast<A*>(bp) == ap ? 'y' : 'n');
  putchar(dynamic_cast<P*>(ap) == nullptr ? 'y' : 'n');
  P* pp = d.pp();
  putchar(dynamic_cast<D*>(pp) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<A*>(pp) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<void*>(pp) == static_cast<void*>(&d) ? 'y' : 'n');
  putchar('\n'); return 0;
}
