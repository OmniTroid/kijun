// expect: exit 1
// [except.ctor]/3: an aggregate initialization terminated by an exception destroys the members whose
// initialization completed ([dcl.init.aggr]), the last first; the int member has nothing to destroy.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { if (c == 'x') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct A { T a; int i; T b; T x; T z; };
int main() { try { A s = { T('a'), 3, T('b'), T('x'), T('z') }; } catch (int e) { putchar('!'); return e; } return 0; }
