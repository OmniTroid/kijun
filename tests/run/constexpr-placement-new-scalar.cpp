// expect: exit 14
// [expr.const.core]/2: placement new-expressions into a local int, an element of a local array and a member of a local
// aggregate within a constant evaluation, whose result pointers designate the objects they create
#include <new>
struct S { int a; int b; };
constexpr int f() {
  int x = 1;
  new (&x) int(4);
  int a[2] = {1, 2};
  int* p = new (&a[1]) int(3);
  S s{1, 2};
  new (&s.b) int(6);
  return x + *p + s.b + a[0];
}
static_assert(f() == 14);
int main() { return f(); }
