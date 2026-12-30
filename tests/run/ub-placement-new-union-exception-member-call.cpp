// expect: undefined
// [expr.new]/27: after the initialization of u.n ended by an exception the union has no active member, so calling the
// destructor for u.n is a member function call for an object outside its lifetime ([basic.life]/7, [class.dtor]/18)
#include <new>
struct N { int v; N(int x) : v(x) { if (x > 1) throw 1; } ~N() {} };
union U { int i; N n; U() : i(0) {} ~U() {} };
int main() {
  U u;
  try { new (&u.n) N(2); } catch (int) {}
  u.n.~N();
  return 0;
}
