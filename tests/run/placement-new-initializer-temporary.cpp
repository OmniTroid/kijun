// expect: exit 1
// [class.temporary]/6: "A temporary bound to a reference in a new-initializer persists until the completion of the
// full-expression containing the new-initializer": the T{2} the reference member binds is destroyed at the end of the
// full-expression of the new-expression, before the next statement ("t" then "x"), unlike the one w's declaration binds,
// destroyed at block exit; [expr.new]/25: the new-initializer's temporaries are evaluated after the allocation function
#include <new>
extern "C" int putchar(int);
struct T { int v; ~T() { putchar('t'); } };
struct W { const T& r; int k; };
int main() {
  W w{T{1}, 1};
  new (&w) W{T{2}, 1};
  putchar('x');
  return w.k;
}
