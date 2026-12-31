// expect: not in the reference yet: implicit object creation by a call of the non-allocating operator new(std::size_t, void*) or operator new[](std::size_t, void*), where the bytes of the region have values (or some indeterminate and some erroneous ones), from which the created objects' values would come (their object representations, build order step 4), is not in the reference yet
// [intro.object]/13, /16, [basic.indet]/1 (S75): the bytes of `new unsigned char[4]()` are zero, from which the value of an
// implicitly created int would come (its object representation, build order step 4): not in the reference yet
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)]();
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  int r = *p;
  delete[] b;
  return r;
}
