// expect: undefined
// [basic.lval]/11, [expr.static.cast]/12, [basic.compound]/5, [intro.object]/16 (S70; before, the int was stored in the unsigned
// char element's cell): w.c[0] is an element of an array of unsigned char, which began its lifetime with w, so implicit object
// creation may have created objects in it ([intro.object]/16's first sentence); but the pointer static_cast gives from void* still
// points to the element w.c[0], since no object of type int is pointer-interconvertible with it (an implicitly created int would be
// nested within the array, [intro.object]/4, which is not pointer-interconvertibility, [basic.compound]/5), so the write accesses
// either w.c[0], not type-accessible through int, or an element whose lifetime the created object ended ([basic.life]/2):
// undefined under every choice (MODEL.md 9.4's S70 [I])
struct W { int pad; unsigned char c[4]; };
int main() { W w{}; *static_cast<int*>(static_cast<void*>(w.c)) = 3; return 0; }
