// expect: exit 4
// [class.dtor]/8, [class.union.anon]/2 (S60): an anonymous union variable with static storage duration with such a member,
// in a namespace and in a block: nothing destroyed at termination
extern "C" int putchar(int);
struct S { S() {} ~S() { putchar('~'); } };
static union { S s; int i; };
int f() { static union { S t; int j; }; j = 2; return j; }
int main() { i = 2; return i + f(); }
