// expect: exit 12
// [obj.lifetime]/5, [class.bit]/1, [basic.start.static]/2 (S84; DESIGN.md component 1's bit-field policy): the padding byte 1 of an S
// created over a static B is B's byte holding x (5) in its low bits and zero padding bits above: 5
#include <new>
struct B { char a; unsigned x : 4; short s; int k; };
struct S { char a; int b; };
B bb{1, 5, 2, 3};
int main() {
  S* q = static_cast<S*>(operator new(sizeof(S), &bb));
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q->a + 1));
  int r = *p + 7;
  new (&bb) B{1, 5, 2, 3};
  return r;
}
