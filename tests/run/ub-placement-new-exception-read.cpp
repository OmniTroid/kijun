// expect: undefined
// [basic.life]/8: after the initialization of the object a placement new-expression creates ends by an exception, no object
// occupies the storage, and reading through the variable's name accesses none
#include <new>
struct T { int v; T(int x) : v(x) { if (x > 1) throw 1; } };
int main() {
  T t(1);
  try { new (&t) T(2); } catch (int) {}
  return t.v;
}
