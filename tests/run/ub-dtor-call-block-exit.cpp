// expect: undefined: an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again [class.dtor]/18, [basic.life]/11
// [class.dtor]/18's example, [basic.life]/11 (S61): an automatic object destroyed explicitly, then its block left in a way that
// destroys it implicitly
extern "C" int putchar(int);
struct S { ~S() { putchar('s'); } };
int main() { { S s; s.~S(); } putchar('|'); return 0; }
