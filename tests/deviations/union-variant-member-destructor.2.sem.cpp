// expect: exit 7
// [class.dtor]/7, /8 (S60): a class whose anonymous union member has such a variant member: the anonymous union's destructor is
// trivial, so is the class's, and its constructor's mem-initializer constructs the variant member
extern "C" int putchar(int);
struct S { S() : v(7) {} ~S() { putchar('~'); } int v; };
struct X { union { S s; int i; }; X() : s() {} };
int main() { X x; return x.s.v; }
