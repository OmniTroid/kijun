// expect: ill-formed: line 6: the non-const member function 'set' is called for a const object
// [dcl.fct]/1, [expr.type]/2, [over.match.funcs.general]/4 (S93): the const prvalue a call through a pointer to a function
// returning `const S` gives has no non-const member function called on it
struct S { int v; void set(int x) { v = x; } };
const S g() { return S{4}; }
int main() { const S (*p)() = g; p().set(1); return 0; }
