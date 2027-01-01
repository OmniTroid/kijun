// expect: exit 11
// [obj.lifetime]/5, [intro.object]/8 (S84): an H created over a byte of value 4: its empty member e's byte is a padding byte of H,
// with the storage's value, which a read of H's object representation through unsigned char gives
#include <new>
struct E { };
struct H { E e; };
int main() {
  alignas(H) unsigned char buf[1] = {4};
  H* q = static_cast<H*>(operator new(sizeof(H), &buf));
  E* e = &q->e;
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(q));
  return *p + 7 + (e != nullptr ? 0 : 1);
}
