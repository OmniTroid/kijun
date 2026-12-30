// expect: exit 22
// [basic.life]/9, /10 (S67, S62): a second placement new-expression of the same type in storage operator new returned creates a
// new object that the first is transparently replaceable by, so the first pointer designates it
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() {
  void* p = operator new(sizeof(S));
  S* q = new (p) S(1);
  S* q2 = new (q) S(2);
  int r = q->v * 10 + q2->v;
  q->~S();
  operator delete(p);
  return r;
}
