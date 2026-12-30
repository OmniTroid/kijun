// expect: undefined
// [basic.life]/2, /8 (S70): the int access through the call's result created an int in the array of unsigned char, which ended the
// lifetimes of the elements it overlaps (it is not nested within them); a later write through a glvalue of type int to w.c[0] by a
// pointer the static_cast from void* gives to that element (no int is pointer-interconvertible with it) accesses an object outside its
// lifetime, and one not type-accessible through int besides ([basic.lval]/11, which the machine reports first)
#include <new>
struct W { int pad; unsigned char c[4]; };
int main() {
  W w;
  int* p = static_cast<int*>(operator new(sizeof(int), w.c));
  *p = 3;
  *static_cast<int*>(static_cast<void*>(&w.c[0])) = 4;
  return 0;
}
