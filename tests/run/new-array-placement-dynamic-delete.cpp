// expect: exit 1
// [basic.life]/10, [expr.delete]/2 (S66, docs/UNCLEAR.md): an array placement new-expression in place of the array object an array
// new-expression created: the original pointer designates the new array, and the array delete expression of it destroys the new
// elements and deallocates the storage (`c1c2|c3c4|4|d4d3`); the two pointers are equal
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() {
  S* q = new S[2]{S(1), S(2)};
  putchar('|');
  S* p = new (q) S[2]{S(3), S(4)};
  putchar('|');
  putchar('0' + q[1].v);
  putchar('|');
  bool same = p == q;
  delete[] q;
  putchar('\n');
  return same;
}
