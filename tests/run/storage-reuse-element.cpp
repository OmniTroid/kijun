// expect: exit 9
// [basic.life]/2 (S69): a float created in the storage of an element ends the lifetimes of the element and of the array; an array
// placement new-expression of the array's type at `&buf` transparently replaces the array ([basic.life]/9)
#include <new>
int main() {
  int buf[3] = {1, 2, 3};
  float* f = new (buf + 1) float(1.5f);
  int r = *f > 1;
  new (&buf) int[3]{2, 3, 3};
  return r + buf[0] + buf[1] + buf[2];
}
