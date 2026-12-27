// expect: ill-formed
// [class.default.ctor]/2: a const member without a default member initializer makes the defaulted default
// constructor deleted, through a type alias of a const-qualified type too
typedef const int CI;
struct S { CI m; };
int main() { S s; return 0; }
