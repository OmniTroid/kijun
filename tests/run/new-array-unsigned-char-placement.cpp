// expect: exit 0
// [expr.new]'s amount-of-space paragraph and its note on "the common idiom", [intro.object]/3, /4, [basic.life]/2 (S75): the
// start of an array new-expression's array of unsigned char is aligned for every object type of its size or less with
// fundamental alignment (the policy: the default new alignment, 16), so placement new-expressions create an int, an array of
// two ints and an int at offset 4 in such arrays; the arrays provide storage and stay within their lifetimes, and delete[] of
// their pointers releases them with the objects nested within them ([basic.life]/1.4)
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)];
  int* p = new (b) int(3);
  int r = *p;
  delete[] b;
  unsigned char* c = new unsigned char[8];
  int* q = new (c) int[2]{1, 2};
  r += q[1];
  int* s = new (c + 4) int(4);
  r += *s + q[0];
  delete[] c;
  return r - 10;
}
