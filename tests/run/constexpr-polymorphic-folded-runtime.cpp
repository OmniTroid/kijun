// expect: exit 31
// [basic.start.static]/2, [class.virtual]/2, [expr.dynamic.cast]/9, [expr.typeid]/4: namespace-scope objects of polymorphic
// classes constant-initialized by constexpr constructors (a member subobject of one too) have, at run time, the records of
// the dynamic type their folded initialization writes (S56): dynamic_cast, typeid and virtual calls on them
#include <typeinfo>
struct A { int v; constexpr A(int x) : v(x) {} constexpr virtual int get() const { return v; } constexpr virtual ~A() {} };
struct C { int c = 1; constexpr virtual ~C() {} };
struct B : A, C { constexpr B(int x) : A(x) {} constexpr int get() const override { return v * 2; } };
B b(5);
constexpr B cb(3);
const A* pa = &cb;
A* pb = &b;
struct M { B m; int k; constexpr M() : m(7), k(1) {} };
M mm;
int main() {
  int r = 0;
  if (dynamic_cast<const B*>(pa) == &cb) r += 1;
  if (dynamic_cast<C*>(pb) == static_cast<C*>(&b)) r += 2;
  if (typeid(*pa) == typeid(B)) r += 4;
  if (typeid(mm.m) == typeid(B) && mm.m.get() == 14) r += 8;
  if (dynamic_cast<void*>(static_cast<A*>(&mm.m)) == &mm.m) r += 16;
  return r;
}
