// expect: ill-formed
// [basic.def]/5: nor an array of an abstract class type
struct S { virtual int f() = 0; };
S a[2];
int main() { return 0; }
