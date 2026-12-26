// expect: exit 0
// [expr.dynamic.cast]/9, the first step: a downcast to the most derived class and to an intermediate
// class, with a base class at a nonzero offset (X first), and a downcast that fails (the object is a B)
extern "C" int putchar(int);
struct A { virtual ~A() {} int a = 1; };
struct B : A { int b = 2; };
struct C : B { int c = 3; };
struct X { virtual void x() {} int xx = 9; };
struct M : X, C { int m = 4; };
int main() {
  C c; A* ap = &c;
  C* cp = dynamic_cast<C*>(ap); putchar(cp == &c ? 'y' : 'n');
  B* bp = dynamic_cast<B*>(ap); putchar(bp == static_cast<B*>(&c) ? 'y' : 'n');
  M m; A* mp = &m;
  putchar(dynamic_cast<M*>(mp) == &m ? 'y' : 'n');
  putchar(dynamic_cast<C*>(mp) == static_cast<C*>(&m) ? 'y' : 'n');
  putchar(dynamic_cast<M*>(mp)->m == 4 ? 'y' : 'n');
  B b; A* bap = &b;
  putchar(dynamic_cast<C*>(bap) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<M*>(bap) == nullptr ? 'y' : 'n');
  putchar('\n'); return 0;
}
