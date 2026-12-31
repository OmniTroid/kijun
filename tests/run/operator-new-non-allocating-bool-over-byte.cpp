// expect: exit 0
// [intro.object]/13, /16, [basic.fundamental]/10 (S80; DESIGN.md component 1: the bytes 0 and 1 are false and true): bools created
// over bytes holding 1 and 0
#include <new>
int main() {
  unsigned char c = 1, d = 0;
  bool* b = static_cast<bool*>(operator new(sizeof(bool), &c));
  bool* e = static_cast<bool*>(operator new(sizeof(bool), &d));
  return *b && !*e ? 0 : 1;
}
