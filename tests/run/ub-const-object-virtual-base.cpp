// expect: undefined
// [dcl.type.cv]/4: a modification of a member of a virtual base class subobject of a const object
struct V { int v; };
struct D : virtual V { D() {} };
int main() { const D d; const_cast<D&>(d).v = 2; return 0; }
