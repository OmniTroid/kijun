// expect: exit 1
// [except.ctor]/3: a member's constructor throws: the members and base class subobjects whose
// initialization completed are destroyed in the reverse order, and the object's destructor does not run.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { if (c == 'x') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct B { T t; B() : t('b') {} ~B() { putchar('~'); putchar('B'); } };
struct S : B { T a; T x; T z; S() : a('a'), x('x'), z('z') { putchar('S'); } ~S() { putchar('~'); putchar('S'); } };
int main() { try { S s; } catch (int e) { putchar('!'); return e; } return 0; }
