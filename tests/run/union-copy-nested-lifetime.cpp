// expect: exit 0
// [class.copy.assign]/13, [basic.life]/1 (S88): the assignment of a union creates in the destination each object nested within the
// source and begins its lifetime, so `w.s.k`, whose lifetime a pseudo-destructor call had ended while `w.s` was active, is within its
// lifetime after `w = u` (`beginNested`). Before S88 its read was called undefined ([basic.life]/8). Clang 21 and GCC 16 exit 0
struct S { int k; int m; };
union U { S s; int i; };
int main() { U u; u.s.k = 5; u.s.m = 6; U w; w.s.k = 1; w.s.m = 2; using I = int; w.s.k.~I(); w = u; return w.s.k - 5; }
