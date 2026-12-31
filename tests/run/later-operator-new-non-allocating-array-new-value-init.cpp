// expect: not in the reference yet: a read of an object that implicit object creation by a call of a non-allocating form created in storage whose bytes had values, with no value written since, whose value would come from that storage's object representation ([intro.object]/13, [basic.types.general]/4; build order step 4) or be indeterminate, is not in the reference yet
// [intro.object]/13, /16, [basic.indet]/1 (S75; S76: the stop is at the read): the bytes of `new unsigned char[4]()` are zero, from
// which the value of the implicitly created int, read before any write, would come (its object representation, build order step 4)
#include <new>
int main() {
  unsigned char* b = new unsigned char[sizeof(int)]();
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  int r = *p;
  delete[] b;
  return r;
}
