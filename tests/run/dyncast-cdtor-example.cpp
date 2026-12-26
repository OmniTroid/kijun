// expect: exit 0
// [class.cdtor]/6, its example without the typeid lines (outside the subset) and without the undefined
// cast (ub-dyncast-cdtor-example.cpp): in B's constructor, run for D's base class subobject, the shared V
// is considered part of a most derived object of class B: `dynamic_cast<B*>(v)` gives this, a cast to D
// or to A fails, and the cast to void* gives B's subobject. The record of the dynamic type of the shared
// V holds B, at the place of D's B (MODEL.md 14).
extern "C" int putchar(int);
struct V {
  virtual void f() {}
};
struct A : virtual V { };
struct B : virtual V {
  B(V*, A*);
};
struct D : A, B {
  D() : B((A*)this, this) { }
};
B::B(V* v, A* a) {
  B* r = dynamic_cast<B*>(v);       // well-defined: v of type V*, V base of B results in B*
  putchar(r == this ? 'y' : 'n');
  putchar(dynamic_cast<D*>(v) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<A*>(v) == nullptr ? 'y' : 'n');
  putchar(dynamic_cast<void*>(v) == static_cast<void*>(this) ? 'y' : 'n');
  putchar(a != nullptr ? 'y' : 'n');
}
int main() { D d; putchar(dynamic_cast<D*>(static_cast<V*>(&d)) == &d ? 'y' : 'n'); putchar('\n'); return 0; }
