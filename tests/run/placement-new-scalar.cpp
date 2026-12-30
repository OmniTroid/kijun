// expect: exit 9
// [basic.life]/9, /10 for scalars: a complete object of type int, an element of an array and a member, each reused by an
// object of its type that its name, the subscript and the member access then designate; a pseudo-destructor call first
// for one ([expr.prim.id.dtor]/3); the new-initializer `(e)` a direct-initialization ([dcl.init.general]/16.9)
#include <new>
typedef int I;
struct P { int a; int b; };
int main() {
  int i = 1;
  new (&i) int(5);
  int j = 2;
  j.~I();
  new (&j) int(2);
  int a[3] = {1, 2, 3};
  new (&a[1]) int(0);
  P p{1, 2};
  new (&p.b) int(2);
  return i + j + a[1] + p.b + a[0] - 1;
}
