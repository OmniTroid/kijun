// expect: exit 0
// [intro.object]/13, /16, [obj.lifetime]/5, [bit.cast]/2 (S80; MODEL.md 9.4's S80 [I], docs/UNCLEAR.md, reading (a)): the float a
// call of the non-allocating form creates over an int has the value its bytes represent, 0x3fc00000 = 1.5f
#include <new>
int main() { int x = 0x3fc00000; float* f = static_cast<float*>(operator new(sizeof(float), &x)); return *f == 1.5f ? 0 : 1; }
