// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [intro.object]/2, [basic.life]/9, [obj.lifetime]/5, [basic.indet]/1 (S84): the S created at the end of arr[0].b transparently
// replaces arr[1] of an automatic default-initialized array, keeping its erroneous padding
#include <new>
struct S { char a; int b; };
int main() {
  S loc[2];
  loc[1].a = 1; loc[1].b = 2; loc[0].a = 0; loc[0].b = 0;
  S* q = static_cast<S*>(operator new(sizeof(S), &loc[0].b + 1));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  unsigned char c = *p;
  int r = c == 0 ? 7 : 8;
  new (&loc) S[2]{};
  return r;
}
