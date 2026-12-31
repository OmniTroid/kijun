// expect: exit 0
// [intro.object]/3, /4, [expr.new] (S75): the elements of an array new-expression's array of a class with a non-trivial
// destructor follow the policy's array cookie (8 bytes after storage aligned to 16: their start aligned to 8); an int created in
// a member array of unsigned char is nested within it and the element, so delete[] destroys the elements and releases the storage
#include <new>
int d;
struct S { ~S() { d++; } unsigned char c[8]; };
int main() {
  S* s = new S[2];
  int* p = new (s[0].c) int(3);
  int* q = new (s[1].c + 4) int(4);
  int r = *p + *q;
  delete[] s;
  return r - 7 + (d == 2 ? 0 : 1);
}
