// expect: exit 57
// [intro.object]/13, [obj.lifetime]/5 (S81): a Q with a byte of padding created over an int: a from byte 0 (7) and b from bytes 2
// and 3 (5); the byte under its padding (3) is no member's
#include <new>
struct Q { char a; short b; };
int main() { int i = 0x00050307; Q* q = static_cast<Q*>(operator new(sizeof(Q), &i)); return q->a + 10 * q->b; }
