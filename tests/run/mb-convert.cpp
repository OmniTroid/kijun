// expect: exit 0
// [conv.ptr]/3: a pointer to a derived class converts to a pointer to each unambiguous base class,
// the base class subobject at its own address; [dcl.init.ref]/5: a reference binds to it;
// [dcl.init.general]/16.6.2.1: an object of a base class is copied from it; [expr.static.cast]/10:
// and back; [expr.eq]: pointers to different base class subobjects compare unequal, and equal after
// conversion to a common base
struct X { int x; };
struct Y { int y; };
struct L { int l; };
struct A : L { int a; };
struct B { int b; };
struct D : X, Y, A { int d; };
int main() {
  D d;
  d.x = 1; d.y = 2; d.l = 3; d.a = 4; d.d = 5;
  X* px = &d;
  Y* py = &d;
  A* pa = &d;
  L* pl = &d;
  if (px->x != 1 || py->y != 2 || pa->a != 4 || pl->l != 3) return 1;
  if ((void*)px == (void*)py || (void*)py == (void*)pa) return 2;
  if ((void*)pl != (void*)pa) return 3;
  if (static_cast<D*>(py) != &d || static_cast<D*>(pl) != &d || static_cast<D*>(px) != &d) return 4;
  if (py != &d || pl != &d) return 5;
  Y& ry = d;
  L& rl = d;
  if (&ry != py || &rl != pl) return 6;
  D& back = static_cast<D&>(ry);
  if (&back != &d) return 7;
  Y y = d;
  A a = d;
  if (y.y != 2 || a.l != 3 || a.a != 4) return 8;
  const Y* cy = static_cast<const D*>(&d);
  return cy->y - 2;
}
