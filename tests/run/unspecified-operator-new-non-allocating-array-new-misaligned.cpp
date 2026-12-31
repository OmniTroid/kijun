// expect: unspecified: a pointer converted from void* to a type whose alignment the address may not satisfy [expr.static.cast]/12
// [expr.static.cast]/12, [basic.align]/1 (S75): at offset 1 of an array new-expression's array of unsigned char, whose start the
// policy aligns to 16 bytes (at least 8 by [expr.new]), the address the non-allocating call returns does not satisfy int's
// alignment requirement, so the pointer value the static_cast gives is unspecified
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  int* p = static_cast<int*>(operator new(sizeof(int), b + 1));
  *p = 1;
  delete[] b;
  return 0;
}
