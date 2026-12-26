// expect: exit 0
// [expr.dynamic.cast]/9 with repeated base classes: "only one object of type C is derived from the
// subobject" counts the C objects whatever their access (M has two C sharing V: the first step fails,
// C is ambiguous, the cast fails); X and M are found; Y, whose C is private, does not have V as a public
// base class subobject, but M has, and Y is an unambiguous public base of M (the second step). From one
// of two A subobjects, crosscasts to the unique B, L and R.
extern "C" int putchar(int);
struct V { virtual ~V() {} };
struct C : virtual V { };
struct X : public C { };
struct Y : private C { };
struct M : X, Y { };
struct A { virtual ~A() {} };
struct L : A { }; struct R : A { };
struct B { virtual ~B() {} };
struct N : L, R, B { };
int main() {
  M m; V* v = static_cast<X*>(&m);
  putchar(dynamic_cast<C*>(v) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<M*>(v) == &m ? 'y' : 'n');
  putchar(dynamic_cast<X*>(v) == &m ? 'y' : 'n');
  putchar(dynamic_cast<Y*>(v) == static_cast<Y*>(&m) ? 'y' : 'n');
  N n; A* a = static_cast<R*>(&n);
  putchar(dynamic_cast<B*>(a) == static_cast<B*>(&n) ? 'y' : 'n');
  putchar(dynamic_cast<L*>(a) == static_cast<L*>(&n) ? 'y' : 'n');
  putchar(dynamic_cast<R*>(a) == static_cast<R*>(&n) ? 'y' : 'n');
  putchar(dynamic_cast<N*>(a) == &n ? 'y' : 'n');
  putchar('\n'); return 0;
}
