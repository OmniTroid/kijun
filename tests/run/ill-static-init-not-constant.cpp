// expect: ill-formed
// [class.static.data]/4: the in-class initializer of a const static data member is a constant expression
int f(); struct S { static const int k = f(); }; int f() { return 1; } int main() { return S::k; }
