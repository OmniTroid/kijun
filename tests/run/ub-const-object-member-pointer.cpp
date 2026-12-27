// expect: undefined
// [dcl.type.cv]/4: a modification of a member of a const object through a pointer to data member
struct S { int a; };
int main() { const S s{1}; int S::* pm = &S::a; const_cast<S&>(s).*pm = 3; return 0; }
