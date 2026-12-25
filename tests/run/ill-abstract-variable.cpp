// expect: ill-formed
// [basic.def]/5: an object is not defined with an abstract class type
struct S { virtual int f() = 0; };
int main() { S s; return 0; }
