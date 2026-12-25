// expect: ill-formed
// [class.default.ctor]/2: a const member without an initializer makes the default constructor deleted
struct S { const int c; }; int main() { S s; return 0; }
