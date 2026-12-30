// expect: exit 0
// [expr.new]/8 (S64): for an invalid bound no allocation function is called and no element is constructed; the exception
// leaves the new-expression before its new-initializer is evaluated
#include <new>
extern "C" int putchar(int);
struct S { S() { putchar('c'); } ~S() { putchar('d'); } };
int f() { putchar('f'); return 1; }
int main() {
  int n = -1;
  try { S* p = new S[n]; delete[] p; } catch (std::bad_alloc&) { putchar('h'); }
  int m = 1;
  try { int* q = new int[m]{f(), f()}; delete[] q; } catch (std::bad_alloc&) { putchar('h'); }
  putchar('\n');
  return 0;
}
// output: hh
