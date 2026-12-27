// expect: exit 4
// [dcl.type.cv]/4, its first example: a const_cast from const int* to int* of a pointer to a non-const object; the
// modification through it is defined. [expr.const.cast]/3: back to const int*, and to its own type (/2)
int i = 2;
int main() {
  const int* cip = &i;
  int* ip = const_cast<int*>(cip);
  *ip = 4;
  const int* back = const_cast<const int*>(ip);
  int* same = const_cast<int*>(ip);
  return *back == 4 && same == &i ? i : 0;
}
