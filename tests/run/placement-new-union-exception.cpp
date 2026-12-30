// expect: exit 4
// [expr.new]/27: the initialization of the union member u.n a placement new-expression creates ends by an exception: the
// deallocation function operator delete(void*, void*) does nothing ([new.delete.placement]/7), and the union is left without
// an active member, so an assignment to u.i begins its lifetime ([class.union.general]/5)
#include <new>
extern "C" int putchar(int);
struct N { int v; N(int x) : v(x) { if (x > 1) throw 1; } ~N() { putchar('n'); } };
union U { int i; N n; U() : i(0) {} ~U() {} };
int main() {
  U u;
  try { new (&u.n) N(2); } catch (int) { putchar('h'); }
  u.i = 4;
  return u.i;
}
