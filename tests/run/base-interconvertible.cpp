// expect: exit 31
// [basic.compound]/4: a standard-layout class object is pointer-interconvertible with its base
// class subobject and its first non-static data member; [expr.static.cast]/12
struct B { int b; };
struct D : B { };                // the members in the base: D, B and B::b share an address
struct E {};
struct F : E { int f; };         // an empty base: F, E and F::f
struct G : B { int g; };         // not standard-layout ([class.prop]/2): members in two classes
int main() {
  int r = 0;
  D d{{7}};
  void* pv = &d;
  B* pb = static_cast<B*>(pv);
  if (pb->b == 7) r += 1;
  int* pi = static_cast<int*>(pv);
  if (*pi == 7 && pi == &d.b) r += 2;
  F f{{}, 9};
  E* pe = static_cast<E*>(static_cast<void*>(&f));
  if (static_cast<void*>(pe) == static_cast<void*>(&f.f) && *static_cast<int*>(static_cast<void*>(&f)) == 9) r += 4;
  G g{{1}, 2};
  void* pg = &g;
  if (pg == static_cast<void*>(&g.b)) r += 8;     // the same address all the same
  if (sizeof(G) == 8 && (void*)&g.g == (void*)(&g.b + 1)) r += 16;
  return r;
}
