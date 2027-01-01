// expect: exit 7
// [obj.lifetime]/5 (S84; familyPadAt, createdPads): an S created over a T of the same layout that an earlier non-allocating call created
// over an automatic array: T's padding is the array's bytes (zero), S's T's, the unsigned char's S's
#include <new>
struct S { char a; int b; };
struct T { char a; int b; };
int main() {
  alignas(S) unsigned char buf[8] = {1, 0, 0, 0, 2, 0, 0, 0};
  T* r = static_cast<T*>(operator new(sizeof(T), &buf));
  S* q = static_cast<S*>(operator new(sizeof(S), r));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  return *p + 7;
}
