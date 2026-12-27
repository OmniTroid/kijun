// expect: exit 0
// [class.temporary]/6, [stmt.dcl]/3, [basic.start.term]/4: a block variable with static storage duration whose
// reference member binds a temporary: the temporary is created the first time control passes through the declaration
// and destroyed just after the variable at termination (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T { const M& m; ~T() { putchar('t'); } };
int f() { static T t{M{1}}; return t.m.v; }
int main() { M y{3}; putchar('a'); f(); putchar('b'); f(); putchar('|'); return 0; }
