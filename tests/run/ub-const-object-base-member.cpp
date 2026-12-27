// expect: undefined
// [dcl.type.cv]/4: a modification of a member of a base class subobject of a const object
struct B { int b; };
struct D : B { D() {} };
int main() { const D d; const_cast<D&>(d).b = 2; return 0; }
