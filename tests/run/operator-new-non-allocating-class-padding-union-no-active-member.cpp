// expect: exit 10
// [obj.lifetime]/5, [basic.types.general]/2, [expr.static.cast]/12 (S84): a U created over bytes: its anonymous union has no active
// member (MODEL.md 9.4's S69 [I]), so its bytes are padding bits of U with the storage's values; byte 0 of U's object representation
// is 3 (before S84 both tools called the read undefined, taking the union's member c for the object read)
#include <new>
struct U { union { char c; int i; }; int k; };
int main() {
  alignas(U) unsigned char buf[8] = {3, 0, 0, 0, 1, 0, 0, 0};
  U* q = static_cast<U*>(operator new(sizeof(U), &buf));
  int k = q->k;
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(q));
  return *p + 7 + k - 1;
}
