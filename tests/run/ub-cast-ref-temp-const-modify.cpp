// expect: undefined: modification of a const object during its lifetime [dcl.type.cv]/4
// [dcl.init.ref]/5.3: the temporary of the static_cast is of type const S (`cv1 T4`), a const object; modifying it
// through a const_cast is undefined
struct S { int v; };
int main() { const S& r = static_cast<const S&>(S{1}); const_cast<S&>(r).v = 2; return r.v; }
