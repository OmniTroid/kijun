// expect: unspecified
// [expr.static.cast]/12, [basic.align]/1 (S76): the call's region at b + 2 overlaps an int a placement new-expression created at b; the
// conversion of the result to float* gives an unspecified pointer value, the address not meeting float's alignment requirement
// whatever the array's address (it is aligned to 16 bytes)
#include <new>
int main() {
  unsigned char* b = new unsigned char[8];
  new (b) int(1);
  float* f = static_cast<float*>(operator new(sizeof(float), b + 2));
  *f = 1.0f;
  delete[] b;
  return 0;
}
