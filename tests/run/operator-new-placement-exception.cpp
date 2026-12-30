// expect: exit 5
// [expr.new]/27, [new.delete.placement]/7 (S67): the initialization of the first object in storage operator new returned ends
// by an exception: operator delete(void*, void*) performs no action and the storage holds no object again, so a later placement
// new-expression creates one there
#include <new>
extern "C" int putchar(int);
struct S { int v; S(int x) : v(x) { if (x == 2) throw 5; putchar('c'); putchar('0' + v); } ~S() { putchar('d'); putchar('0' + v); } };
int main() {
  void* p = operator new(sizeof(S));
  int r = 0;
  try { new (p) S(2); } catch (int e) { r = e; }
  S* q = new (p) S(3);
  q->~S();
  operator delete(p);
  return r;
}
