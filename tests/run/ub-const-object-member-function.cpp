// expect: undefined
// [dcl.type.cv]/4: a modification of a const object by a non-const member function that assigns a member
struct S { int a; void set() { a = 9; } };
int main() { const S s{1}; const_cast<S&>(s).set(); return 0; }
