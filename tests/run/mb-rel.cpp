// expect: exit 0
// [expr.rel]/4: within one base class subobject the later declared member compares greater; [expr.eq]:
// pointers to different base class subobjects compare unequal
struct X { int a; int b; };
struct Y { int y; };
struct D : X, Y { int d; };
int main() {
  D d;
  if (!(&d.a < &d.b)) return 1;
  if ((void*)&d.a == (void*)&d.y || (void*)&d.y == (void*)&d.d) return 2;
  X* px = &d;
  return px == &d ? 0 : 3;
}
