// expect: undefined
// [basic.align]/1 (S75): at offset 1 of an array new-expression's array of unsigned char, whose start the policy aligns to 16
// bytes (at least 8 by [expr.new]'s guarantee for arrays of unsigned char), an int is created in storage that does not meet its
// alignment requirement, whatever the array's address
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  new (b + 1) int(3);
  delete[] b;
  return 0;
}
