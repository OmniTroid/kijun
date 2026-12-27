// expect: undefined
// [dcl.type.cv]/4: a modification of a const object by a user-provided copy assignment operator, which assigns its member
struct S { int a; S& operator=(const S& o) { a = o.a; return *this; } };
int main() { const S s{1}; S t{2}; const_cast<S&>(s) = t; return 0; }
