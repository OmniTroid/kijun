// expect: exit 0
// [expr.static.cast]/10: from a pointer to the A of each of D's two bases, static_cast to that base
// gives the base class subobject, and then to D the whole object
struct A { int a; };
struct X : A { int x; };
struct Y : A { int y; };
struct D : X, Y { };
int main() {
  D d;
  A* p1 = static_cast<X*>(&d);
  A* p2 = static_cast<Y*>(&d);
  X* px = static_cast<X*>(p1);
  Y* py = static_cast<Y*>(p2);
  if (static_cast<D*>(px) != &d || static_cast<D*>(py) != &d) return 1;
  if ((void*)p1 == (void*)p2) return 2;
  return 0;
}
