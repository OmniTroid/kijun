// expect: exit 3
// expect param-end exit: undefined: use of an object outside its lifetime [basic.life]
// [expr.call]/7: whether a parameter is destroyed when its function exits or at the end of the full-expression containing
// the call is implementation-defined (the policy entry ParamEnd, MODEL.md 14): a reference to a parameter of a class with
// a destructor that is not trivial, returned and read within the full-expression, reads it under `itanium` (destroyed
// after `g`'s call) and is undefined under `exit`; [dcl.ref]/6: the binding itself is defined under both
extern "C" int putchar(int);
struct S { int v; ~S() { putchar('d'); } };
const S& self(S s) { const S& q = s; return q; }
int g(int v) { putchar('g'); return v; }
int main() { return g(self(S{3}).v); }
