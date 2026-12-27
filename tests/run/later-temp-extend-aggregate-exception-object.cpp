// expect: not in the reference yet
// [class.temporary]/6, [except.throw]/3: the exception object's reference member bound to a temporary, which persists
// for the exception object's lifetime
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int main() { try { throw T0{M{1}}; } catch (const T0& t) { return t.m.v - 1; } }
