// expect: exit 0
// [basic.types.general]/2, [class.bit]/1 (S82; DESIGN.md component 1): byte 0 of an object whose first member is a bit-field
// wider than its type holds the low bits of its value representation, little-endian from the least significant bit: of a static
// S{-2} 254, of a C{200} 200, of a value-initialized S (zero-initialized) 0, of one a new-expression value-initialized 0
#include <new>
struct S { int x : 40; char z; };
struct C { unsigned char c : 12; char z; };
S s{-2}; C c{200};
int main() {
  if (*static_cast<unsigned char*>(static_cast<void*>(&s)) != 254) return 1;
  if (*static_cast<unsigned char*>(static_cast<void*>(&c)) != 200) return 2;
  S t = S();
  if (*static_cast<unsigned char*>(static_cast<void*>(&t)) != 0) return 3;
  S* n = new S();
  unsigned char b = *static_cast<unsigned char*>(static_cast<void*>(n));
  delete n;
  if (b != 0) return 4;
  t.x = 0x1234; s.x = 7;
  if (*static_cast<unsigned char*>(static_cast<void*>(&t)) != 0x34 || *static_cast<unsigned char*>(static_cast<void*>(&s)) != 7) return 5;
  return 0;
}
