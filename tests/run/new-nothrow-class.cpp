// expect: exit 7
// [expr.new]/24, /25, [new.delete.single]/5, [new.delete.array]/5 (S65): nothrow forms creating objects of class type,
// constructed in order and destroyed by the delete-expressions in reverse order ([expr.delete]/5); the output `abcCBAd` and
// `D` as the compilers give it
extern "C" int putchar(int);
#include <new>
struct S { char c; S() : c('a' + k++) { putchar(c); } ~S() { putchar(c - 32); } static int k; };
int S::k = 0;
struct T { T() { putchar('d'); } ~T() { putchar('D'); } };
int main() {
  S* a = new (std::nothrow) S[3];
  delete[] a;
  T* t = new (std::nothrow) T;
  delete t;
  return S::k + 4;
}
