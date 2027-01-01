// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [obj.lifetime]/5, [basic.indet]/1 (S84): an S created over an automatic default-initialized Q of the same layout has Q's padding,
// erroneous, as its own (Clang exits 8, GCC 7)
#include <new>
struct S { char a; int b; };
struct Q { char a; int b; };
int main() {
  Q w;
  w.a = 1; w.b = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), &w));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  unsigned char c = *p;
  int r = c == 0 ? 7 : 8;
  new (&w) Q{1, 2};
  return r;
}
