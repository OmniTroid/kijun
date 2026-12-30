// expect: undefined
// [basic.life]/11: the initialization of the S a placement new-expression creates in the storage of s ends by an exception,
// so when s's implicit destructor call takes place at block exit, no object of its type occupies the storage ("This is
// true even if the block is exited with an exception")
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { if (x) throw 1; putchar('c'); } ~S() { putchar('d'); } };
int main() {
  try {
    S s(0);
    s.~S();
    try { new (&s) S(1); } catch (int) { putchar('h'); }
  } catch (...) {}
  return 0;
}
