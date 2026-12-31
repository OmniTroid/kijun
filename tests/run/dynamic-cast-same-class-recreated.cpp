// expect: exit 0
// [basic.life]/2, /9, /10 (S75): after a reuse of its storage by a float, an object of the original type created in the storage
// is designated by the old name; a dynamic_cast of a pointer to it to its own class is defined
#include <new>
struct B { int v; };
int main() {
  B d{1};
  new (&d) float(2.0f);
  new (&d) B{3};
  B* q = dynamic_cast<B*>(&d);
  return q->v - 3;
}
