// expect: exit 7
// [obj.lifetime]/5, [expr.new]/24, [dcl.init.general]/5 (S84): an S created over a Q that new Q() value-initialized, whose padding
// is zero, has it as its own
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q* w = new Q();
  S* q = static_cast<S*>(operator new(sizeof(S), w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (w) Q{1, 2};
  delete w;
  return r;
}
