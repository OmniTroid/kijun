// expect: undefined
// [basic.life]/2, /7 (S75; MODEL.md 9.1's S69 [D]): the int a placement new-expression creates in an array new-expression's array
// of char ends the array's lifetime (an array of char provides no storage, [intro.object]/3); a delete-expression of the array's
// pointer is a pointer to an object whose storage was reused used as the operand of a delete-expression
#include <new>
int main() {
  char* b = new char[sizeof(int)];
  int* p = new (b) int(3);
  int r = *p;
  delete[] b;
  return r - 3;
}
