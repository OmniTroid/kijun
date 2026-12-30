// expect: exit 0
// [basic.lval]/11, [intro.object]/13 (S70; before, not in the reference yet): the int objects implicit object creation chose in
// storage operator new returned, read and written through the corresponding type unsigned int at the storage's start
#include <new>
int main() {
  int* q = static_cast<int*>(operator new(8));
  q[0] = -1;
  unsigned* u = static_cast<unsigned*>(static_cast<void*>(q));
  unsigned v = *u;
  *u = 7u;
  int r = q[0];
  operator delete(q);
  return v == 4294967295u && r == 7 ? 0 : 1;
}
