// expect: exit 0
// [class.temporary]/6, /11, [basic.start.term]/4: a reference member of an aggregate with static storage duration
// bound to a temporary: the temporary persists until termination, destroyed just after the variable (S44)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T { const M& m; ~T() { putchar('t'); } };
T t{M{1}};
M x{2};
T u = {M{3}};
int main() { putchar('|'); return t.m.v + u.m.v - 4; }
