// expect: ill-formed
// [class.abstract]/4: a class whose final overrider of a pure virtual function is pure is abstract
struct S { virtual int f() = 0; virtual int g() = 0; };
struct Q : S { int f() override { return 1; } };
int main() { Q q; return 0; }
