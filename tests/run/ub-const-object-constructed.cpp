// expect: undefined
// [dcl.type.cv]/4: a modification of a member of a const object of a class with a user-provided constructor, after it ended ([class.ctor.general]/4)
struct S { int a; S() : a(1) {} };
int main() { const S s; const_cast<S&>(s).a = 2; return 0; }
