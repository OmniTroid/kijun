// expect: exit 7
// [intro.object]/2, [basic.life]/9, [obj.lifetime]/5 (S84): the S created at the end of arr[0].b is arr[1]'s storage exactly, an
// element new S[2]() value-initialized (padding zero), which it transparently replaces, keeping that padding
#include <new>
struct S { char a; int b; };
int main() {
  S* arr = new S[2]();
  arr[1].a = 1; arr[1].b = 2;
  S* q = static_cast<S*>(operator new(sizeof(S), &arr[0].b + 1));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7 + (q == &arr[1] ? 0 : 100);
}
