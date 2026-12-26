// expect: exit 2
// [except.ctor]/4: the compound-statement of a delegating constructor exits via an exception: the
// object's destructor is invoked (its target constructor had completed).
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct S { T a; S(int) : a('a') { putchar('t'); } S() : S(1) { putchar('d'); throw 2; } ~S() { putchar('~'); } };
int main() { try { S s; } catch (int e) { putchar('!'); return e; } return 0; }
