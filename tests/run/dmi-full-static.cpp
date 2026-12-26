// expect: exit 0
// [intro.execution]/5, [class.temporary]/4, [basic.start.static]/2, [stmt.dcl]/3: a variable with static storage duration and a block
// variable with static storage duration, dynamically initialized (the temporary's destructor is not
// trivial); and T(), whose destructor is trivial, in a constant initialization
extern "C" int putchar(int);
struct S { int v = 1; S() { putchar('c'); } ~S() { putchar('s'); } };
struct M { M() { putchar('m'); } };
struct D { int y = S().v; M m; };
struct T { int v = 2; };
struct C { int y = T().v; };
D g;
C k;
int main() { putchar('|'); static D d; putchar('0' + k.y); putchar('\n'); }
