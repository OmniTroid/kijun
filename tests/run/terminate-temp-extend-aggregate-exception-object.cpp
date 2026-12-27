// expect: terminate
// [class.temporary]/6, [except.throw]/4, [except.handle]/8: no handler: std::terminate, the exception object never
// destroyed, nor the temporary its reference member extended (GCC destroys that one before std::terminate, Clang not;
// MODEL.md 14)
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
struct T1 { const M& m; ~T1() { putchar('t'); } };
int main() { throw T1{M{3}}; }
