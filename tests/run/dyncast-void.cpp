// expect: exit 0
// [expr.dynamic.cast]/8: to a pointer to cv void, the most derived object: from a base class subobject at
// a nonzero offset, compared with static_cast<void*>(&d) ([conv.ptr]/2: the address of the object); of a
// member subobject and of an array element, which are most derived objects ([intro.object]/6)
extern "C" int putchar(int);
struct A { virtual ~A() {} int a = 1; };
struct B { virtual ~B() {} int b = 2; };
struct D : A, B { int d = 4; };
struct H { int h = 0; D d; };
int main() {
  D d; B* bp = &d;
  void* v = dynamic_cast<void*>(bp);
  const void* cv = dynamic_cast<const void*>(static_cast<const B*>(bp));
  putchar(v == static_cast<void*>(&d) ? 'y' : 'n');
  putchar(cv == static_cast<const void*>(&d) ? 'y' : 'n');
  putchar(static_cast<void*>(bp) != v ? 'y' : 'n');
  H h; B* hb = &h.d;
  putchar(dynamic_cast<void*>(hb) == static_cast<void*>(&h.d) ? 'y' : 'n');
  D arr[2]; B* ab = &arr[1];
  putchar(dynamic_cast<void*>(ab) == static_cast<void*>(&arr[1]) ? 'y' : 'n');
  putchar(static_cast<D*>(dynamic_cast<void*>(ab)) == &arr[1] ? 'y' : 'n');
  putchar('\n'); return 0;
}
