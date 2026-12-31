// expect: undefined: read of a bool whose object representation (a byte implicit object creation created it over) is no value representation of bool, whose only values are false (byte 0) and true (byte 1) [conv.lval]/3
// [conv.lval]/3.3, [intro.object]/13, [obj.lifetime]/5 (S81): an F created over an unsigned short holding 0x0201: its bool member f
// over the byte 2, which is no value representation of bool (DESIGN.md component 1), undefined when read
#include <new>
struct F { unsigned char c; bool f; };
int main() { unsigned short u = 0x0201; F* p = static_cast<F*>(operator new(sizeof(F), &u)); return p->f ? 1 : 0; }
