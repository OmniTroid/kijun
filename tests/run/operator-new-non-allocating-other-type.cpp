// expect: exit 1
// [intro.object]/13, /16, [obj.lifetime]/5 (S70, S76: a stop at the read; S80; MODEL.md 9.4's S80 [I], docs/UNCLEAR.md, reading (a)):
// the float the call creates over the int has the value its bytes represent, 0x00000001, a subnormal number, not 0.0f
#include <new>
int main() { int x = 1; float* f = static_cast<float*>(operator new(sizeof(float), &x)); return *f == 0.0f ? 0 : 1; }
