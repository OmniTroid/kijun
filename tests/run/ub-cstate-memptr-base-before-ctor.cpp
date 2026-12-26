// expect: undefined: a base class of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1, [conv.mem]/2: pm, converted from `int B::*` to `int D::*`, selects the member in
// d's base class subobject B; `d.*pm` in d's own initializer refers to that base class of d before D's
// constructor begins (MODEL.md 14 [I]: as `d.B::x` would). Clang and GCC do not diagnose it at run time.
struct B { int x = 1; };
struct D : B { int y; D(int v) : y(v) {} };
int D::* pm = &B::x;
int main() { D d(d.*pm); return d.y; }
