// expect: exit 1
// [class.dtor]/7, /8 (S60, P3074R7): a union's defaulted destructor is deleted only by /7's union rules, none of which a
// variant member with a non-trivial destructor and no default member initializer meets; it is trivial
extern "C" int putchar(int);
struct S { S() {} ~S() { putchar('~'); } };
union U { S s; int i; U() : i(1) {} };
U u;
int main() { return u.i; }
