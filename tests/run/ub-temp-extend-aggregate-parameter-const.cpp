// expect: undefined
// [class.temporary]/6, [dcl.init.ref]/5, [dcl.type.cv]/4: the temporary a parameter's reference member binds is a
// const object ("cv1 T4"); modifying it is undefined
extern "C" int putchar(int);
struct M { int v; ~M() { putchar(48 + v); } };
struct T0 { const M& m; };
int f(T0 t) { const_cast<M&>(t.m).v = 5; return t.m.v; }
int main() { return f(T0{M{1}}) - 5; }
