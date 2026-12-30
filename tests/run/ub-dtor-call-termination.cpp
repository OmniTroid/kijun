// expect: undefined: an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again [class.dtor]/18, [basic.life]/11
// [basic.life]/11, [class.dtor]/18 (S61): an object with static storage duration destroyed explicitly, then at termination
extern "C" int putchar(int);
struct S { ~S() { putchar('s'); } };
S g;
int main() { g.~S(); putchar('|'); return 0; }
