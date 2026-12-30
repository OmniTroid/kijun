// expect: exit 19
// [intro.object]/2, [basic.life]/9, [class.union.general]/6 (S66): an array placement new-expression in place of an array member of
// an object within its lifetime, which is then a subobject of it, and in place of a union's array member, which becomes the
// union's active member
#include <new>
struct A { int m[2]; int z; };
union U { int a[2]; long l; };
int main() {
  A x{{1, 2}, 5};
  int* p = new (x.m) int[2]{3, 4};
  U u;
  u.l = 9;
  new (u.a) int[2]{6, 7};
  return p[1] + x.m[0] + x.z + u.a[1];
}
