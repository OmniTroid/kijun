// expect: exit 7
// [obj.lifetime]/5, [dcl.init.general]/5, /8 (S84): an S created over an automatic Q of the same layout value-initialized by Q(),
// whose padding bits are zero (S83's marks), has them as its own
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q w = Q();
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&w) Q{1, 2};
  return r;
}
