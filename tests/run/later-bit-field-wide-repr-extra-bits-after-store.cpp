// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created over the extra bits of a bit-field wider than its type after a store to it, which the draft gives no value (Clang writes zero bits, GCC keeps them), with no value written since, is not in the reference yet
// [class.bit]/1, [basic.types.general]/2 (S82; MODEL.md 9.1's S82 [I], docs/UNCLEAR.md): after a store to a bit-field wider than
// its type its extra bits, padding bits, have no value the draft gives (Clang 21 writes zero bits, GCC 16 keeps those it had), so
// the b of a P created over them is not known to the machine: a stop, not a guess; S84: its message names the case
#include <new>
struct S { int x : 40; char z[3]; };
struct P { int a; int b; };
S s{5, {1, 2, 3}};
int main() {
  P* p = static_cast<P*>(operator new(sizeof(P), &s));
  return p->b == 0x03020100 ? 0 : 1;
}
