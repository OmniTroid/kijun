// expect: exit 7
// [obj.lifetime]/5, [intro.object]/13, [basic.start.static]/2 (S84; docs/UNCLEAR.md's [obj.lifetime]/5 entry; was later-): an S
// created over a static Q of the same layout, whose padding is zero (S81's [I]), has Q's padding bytes as its own, zero by reading (a)
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
Q w{1, 2};
int main() {
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&w) Q{1, 2};
  return r;
}
