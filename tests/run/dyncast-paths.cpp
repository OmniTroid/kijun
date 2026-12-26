// expect: exit 0
// [expr.dynamic.cast]/9 with [class.paths]/1: a virtual base class reached by a private and a public path
// is a public base class subobject of the most derived object (MODEL.md 14 [I]); W in A, reached only
// through A's private base-specifier, is not a public base class subobject of A, so the first step
// fails for A and the second finds it, A being an unambiguous public base of E
extern "C" int putchar(int);
struct W { virtual ~W() {} };
struct A : private virtual W { };
struct B : public virtual W { };
struct C : public A, public B { };
struct Q { virtual ~Q() {} };
struct E : C, Q { };
struct V { virtual ~V() {} };
struct X : private virtual V { };
struct Y : public virtual V { };
struct Z : public X, public virtual V { };
struct M : Z, Y { };
int main() {
  E e; W* w = static_cast<B*>(&e);
  putchar(dynamic_cast<C*>(w) == &e ? 'y' : 'n');
  putchar(dynamic_cast<E*>(w) == &e ? 'y' : 'n');
  putchar(dynamic_cast<A*>(w) == static_cast<A*>(&e) ? 'y' : 'n');
  putchar(dynamic_cast<Q*>(w) == static_cast<Q*>(&e) ? 'y' : 'n');
  M m; V* v = static_cast<Y*>(&m);
  putchar(dynamic_cast<X*>(v) == static_cast<X*>(&m) ? 'y' : 'n');
  putchar(dynamic_cast<Z*>(v) == static_cast<Z*>(&m) ? 'y' : 'n');
  putchar(dynamic_cast<M*>(v) == &m ? 'y' : 'n');
  putchar('\n'); return 0;
}
