// expect: exit 7
// [expr.prim.id.dtor]/1, /2, /3, [expr.call]/4 (S61): pseudo-destructor calls with no observable effect: `0 .T::~T()` on a
// prvalue, and calls ending the lifetime of objects of arithmetic, enumeration, pointer and pointer-to-member type not used
// afterwards, a union member before another member becomes active ([class.union.general]/5)
enum E { ea };
enum class F { fb };
typedef E TE;
struct S { int m; };
typedef int S::* MP;
typedef int* P;
using I = int;
union U { int* p; long l; };
int main() {
  0 .I::~I();
  I x = 3;
  P p = &x;
  p->~I();
  E e = ea; e.~E();
  F f = F::fb; f.~F();
  E g = ea; g.~TE();
  P q = nullptr; q.~P();
  MP mp = &S::m; mp.~MP();
  U u; u.p = nullptr; u.p.~P(); u.l = 7;
  return u.l;
}
