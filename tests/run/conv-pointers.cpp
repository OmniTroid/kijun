// expect: exit 255
// [conv.ptr]/3: a pointer to a derived class converts to a pointer to its base class subobject, the
// null pointer value to the null pointer value; [expr.static.cast]/11 back; [expr.type]/4: the
// composite pointer type of pointers to a base and a derived class points to the base
struct A { int a = 1; };
struct B : A { int b = 2; };
struct C : B { int c = 3; };
struct E { };
struct F : E { int f = 4; };
int main() {
  int r = 0;
  C c;
  B* pb = &c;
  A* pa = &c;                      // two hops
  A* pa2 = pb;
  if (pb->b == 2 && pa->a == 1 && pa == pa2 && (void*)pa == (void*)&c) r += 1;
  C* back = static_cast<C*>(pa);
  if (back == &c && back->c == 3 && static_cast<B*>(pa) == pb) r += 2;
  B* null = nullptr;
  A* an = null;
  if (an == nullptr && static_cast<C*>(an) == nullptr) r += 4;
  if (pb == &c && &c == pb && pa == pb && !(pa != &c)) r += 8;     // composite pointer types
  const B* cb = &c;
  const C* cc = static_cast<const C*>(cb);
  if (cc->c == 3) r += 16;
  C arr[2];
  B* pe = &arr[1];
  if (static_cast<C*>(pe) == &arr[1] && static_cast<C*>(pe) - arr == 1) r += 32;
  F f;
  E* pf = &f;                      // an empty base at the address of f
  if ((void*)pf == (void*)&f && static_cast<F*>(pf)->f == 4) r += 64;
  bool k = r > 0;
  A* pick = k ? pb : &c;           // B* and C*: B*
  B* pick2 = k ? &c : pb;
  if (pick == pa && pick2 == pb) r += 128;
  return r;
}
