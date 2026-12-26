// expect: exit 39
// [stmt.dcl]/3: the initialization of a block variable with static storage duration that exits via an
// exception is not complete and is tried again the next time control enters the declaration.
extern "C" int putchar(int);
int n = 0;
struct S { int v; S() : v(++n) { putchar('0' + n); if (n < 3) throw n; } ~S() { putchar('~'); } };
int f() { static S s; return s.v; }
int main() { int r = 0; for (int i = 0; i < 5; i++) { try { r += f(); } catch (int e) { r += 10 * e; } } return r; }
