// expect: exit 4
// [dcl.fct]/1, [expr.type]/2 (S93; before, a stop): a call through a pointer to a function returning `const S` is a
// const prvalue of class type, on which a const member function is called
struct S { int v; int get() const { return v; } void set(int x) { v = x; } };
const S g() { return S{4}; }
int main() { const S (*p)() = g; return p().get(); }
