// expect: undefined: modification of a const object during its lifetime [dcl.type.cv]/4
// [dcl.init.ref]/5.3: a const B& bound to a prvalue of D materializes it as a const D (`cv1 T4`), its base class
// subobject a const object too; before S43 only a temporary of the referenced type was const (a bug of S42)
struct B { int x; };
struct D : B { int y; };
int main() { const B& r = D{{1}, 2}; const_cast<B&>(r).x = 3; return r.x; }
