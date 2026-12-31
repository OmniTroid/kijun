// expect: exit 155
// [intro.object]/13, [obj.lifetime]/5, [class.bit]/1 (S81): bit-fields created over the bytes of an array of unsigned char providing
// storage: a from bits 0 to 2 of byte 0 (0x2d: 5), b from bits 3 to 7 (5), c from byte 1 (9): 5 + 10 * 5 + 100
#include <new>
struct B { unsigned a : 3; unsigned b : 5; unsigned char c; };
alignas(B) unsigned char buf[4] = {0x2d, 9, 0, 0};
int main() { B* p = static_cast<B*>(operator new(sizeof(B), buf)); return p->a + 10 * p->b + 100 * (p->c == 9); }
