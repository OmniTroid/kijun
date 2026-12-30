// expect: exit 0
// [basic.life]/2, /6, /10, [expr.new]/24 (S66): an array placement new-expression creating two objects of a class with a
// user-provided constructor and destructor in place of an array of them: no destructor is called for the old elements, the new
// ones are constructed in order, and at block exit the destruction of the variable destroys the new elements (`c1c2|c3c4|43|d4d3`)
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() {
  {
    S buf[2] = {S(1), S(2)};
    putchar('|');
    S* p = new (buf) S[2]{S(3), S(4)};
    putchar('|');
    putchar('0' + p[1].v);
    putchar('0' + buf[0].v);
    putchar('|');
  }
  putchar('\n');
  return 0;
}
