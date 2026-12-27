// expect: undefined
// [dcl.type.cv]/4: a modification of an element of a const array of a class with a constructor and a destructor, between them
struct S { int a; S() : a(1) {} ~S() {} };
int main() { const S a[2]; const_cast<S&>(a[1]).a = 2; return 0; }
