// expect: exit 15
// [expr.new]/11: a placement new-expression is a prvalue of type pointer to the allocated type that points to the object
// created, here at the address its argument gives ([new.delete.placement]/2); `::new` ([expr.new]/13); the parenthesized
// nofun-type-id form `new (p) (int)(6)`; a pointer type `int*` as a new-type-id; a const-qualified allocated type, a const
// complete object with dynamic storage duration created where a non-const one was ([basic.life]/9, /12)
#include <new>
struct S { int v; };
int main() {
  int i = 1;
  int* q = new (&i) int(3);
  int r = q == &i;
  ::new (&i) int(5);
  int k = 1;
  new (&k) (int)(6);
  int* p = &i;
  new (&p) int*(nullptr);
  S s{1};
  const S* cs = new (&s) const S{2};
  return r + i + k + (p == nullptr) + cs->v;
}
