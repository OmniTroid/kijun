// expect: exit 0
// [basic.start.static]/2, [expr.const.init]/7: a block variable with static storage duration whose constant initializer
// reads an automatic variable usable in constant expressions (k) is initialized at the program's start, its value
// written as an expression (Env.foldInit, Env.litOfVal); [conv.ptr]/3, [class.mi]/6: the value points into the virtual
// base class subobject of a static object, reached through the virtual base class (glvAt; before S47 a stop), of a
// most derived object, of a member and of an array element, directly and through a virtual base of a virtual base
struct A { int a = 1; };
struct B : virtual A { int b = 2; };
struct D : B { int d = 3; };
struct C : virtual B { int c = 4; };
struct E { int x = 5; D d; };
D dd;
E ee;
D arr[2];
C cc;
int main() {
  constexpr int k = 0;
  static A* p = &dd + k;
  static int* q = &(&dd + k)->a;
  static A* s = &ee.d + k;
  static A* t = &arr[1] + k;
  static A* u = &cc + k;
  static B* w = &cc + k;
  int f = 0;
  if (p != static_cast<A*>(&dd) || p->a != 1) f |= 1;
  if (q != &dd.a) f |= 2;
  if (s != static_cast<A*>(&ee.d)) f |= 8;
  if (t != static_cast<A*>(&arr[1]) || t == static_cast<A*>(&arr[0])) f |= 16;
  if (u != static_cast<A*>(&cc) || w != static_cast<B*>(&cc) || w->b != 2) f |= 32;
  return f;
}
