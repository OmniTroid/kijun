// expect: undefined: read of an indeterminate value of unsigned char type where it is none of the uses that may produce one (the initialization of or assignment to an object of that type, an operand of a conditional, comma or cast to that type the use carries, a discarded-value expression): an integral promotion, another conversion, an operand of a built-in operator or a condition [basic.indet]/2
// [obj.lifetime]/5, [basic.indet]/1, /2 (S84): an S created over a Q that new Q default-initialized has Q's indeterminate padding; the
// unsigned char created over it may initialize c, whose comparison is undefined
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q* w = new Q;
  w->a = 1; w->b = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  unsigned char c = *p;
  int r = c == 0 ? 7 : 8;
  new (w) Q{1, 2};
  delete w;
  return r;
}
