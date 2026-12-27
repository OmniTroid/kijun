// expect: undefined
// [dcl.type.cv]/4: a modification of a member of the temporary of class type a reference to const binds ([dcl.init.ref]/5)
struct S { int a; };
int main() { const S& r = S{1}; const_cast<S&>(r).a = 2; return 0; }
