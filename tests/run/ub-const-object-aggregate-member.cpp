// expect: undefined
// [dcl.type.cv]/4: a modification of a member of a const aggregate ([basic.type.qualifier]/1: a non-mutable subobject of a const object)
struct S { int a; };
int main() { const S s{1}; const_cast<S&>(s).a = 2; return 0; }
