// expect: undefined
// [class.temporary]/6, [basic.life]/4: `T{M{1}}.m` names a reference member, which is not one of the forms, so neither
// the aggregate temporary nor the M it binds is extended: both are destroyed at the end of the full-expression and the
// reference dangles
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int main() { const M& r = T0{M{1}}.m; return r.v; }
