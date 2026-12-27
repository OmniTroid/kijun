// expect: exit 3
// [dcl.init.ref]/5, [basic.start.static]/2, [expr.const.core]/9: a reference to a base class bound to a static object
// whose constructor is user-provided, and the address of its member, are constant-initialized: the machine performs
// those initializations as the constant expressions they are, before the object's constructor begins, without the
// checks of [class.cdtor]/1 (S46; before, both tools called the program undefined: "a base class of an object referred
// to before its constructor begins").
struct B { int b; };
struct D : B { int d; D() : d(2) { b = 1; } };
D d;
const B& r = d;
int* q = &d.d;
int main() { return r.b * 3 + *q - 2; }
