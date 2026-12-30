// expect: undefined: a destructor invoked for an object whose lifetime has ended [class.dtor]/18
// [class.dtor]/18 (S61): a second explicit destructor call for an object whose lifetime the first ended
extern "C" int putchar(int);
struct S { ~S() { putchar('s'); } };
int main() { S s; s.~S(); s.~S(); return 0; }
