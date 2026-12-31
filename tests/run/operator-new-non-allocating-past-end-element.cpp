// expect: exit 0
// [intro.object]/13, /14, /16 (S77): a pointer past the end of `a[0]` (an object that is not an array element is a one-element array,
// [expr.add]/4; here an element, the pointer `&a[0] + 1` is the pointer to `a[1]`) and one past the end of an array member at the
// next member: the int created in each region is the object of its type whose storage it exactly overlays (MODEL.md 9.1's S77 [I])
#include <new>
struct S { int a[2]; int b; };
int main() {
  int a[3] = {1, 2, 3};
  int* q = static_cast<int*>(operator new(sizeof(int), &a[0] + 1));
  *q = 7;
  S s{{1, 2}, 3};
  int* r = static_cast<int*>(operator new(sizeof(int), s.a + 2));
  *r = 4;
  return (a[1] - 7) + (s.b - 4) + (*q - a[1]);
}
