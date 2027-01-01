// expect: exit 7
// [expr.static.cast]/12, [intro.object]/1, /13, [basic.lval]/11, [basic.indet]/2 (S84, a bug since S68 and S70): a pointer converted
// from void* to unsigned char* at the start of storage an allocation function returned, holding a U implicit object creation created,
// points to the U: the member c of its anonymous union, of which implicit object creation made no member active (MODEL.md 9.4's S69
// [I]), is no object it can point to ("an object b of type similar to T that is pointer-interconvertible with a"; a union member is
// created when it becomes active). So *p reads byte 0 of the U's object representation, indeterminate, which initializing an unsigned
// char may produce; before S84 both tools took c for the object read and called the read undefined ([basic.life]/8)
#include <new>
struct U { union { unsigned char c; int i; }; int k; };
int main() {
  void* v = operator new(8);
  U* q = static_cast<U*>(v);
  q->k = 1;
  unsigned char* p = static_cast<unsigned char*>(v);
  unsigned char c = *p;
  (void)c;
  int r = 6 + q->k;
  operator delete(v);
  return r;
}
