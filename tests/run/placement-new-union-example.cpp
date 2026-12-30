// expect: exit 7
// [class.union.general]/6's example as written: M has a non-trivial destructor and N a non-trivial constructor (they
// declare virtual functions); "the active member of u can be safely switched from m to n using the destructor and
// placement new-expression"; a virtual call on the new member uses its record of the dynamic type
#include <new>
extern "C" int putchar(int);
struct M { virtual int f() { return 1; } virtual ~M() { putchar('m'); } };
struct N { int v = 7; virtual int g() { return v; } };
union U { M m; N n; U() : m() {} ~U() {} };
int main() {
  U u;
  u.m.~M();
  new (&u.n) N;
  return u.n.g();
}
