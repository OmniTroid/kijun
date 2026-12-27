// expect: ill-formed
// [class.base.init]/8: a mem-initializer binds a reference member of the member's aggregate to a temporary expression
// (MODEL.md 14 [I]: a reference member of a subobject the mem-initializer initializes is one; S44)
struct M { int v; };
struct T { const M& m; };
struct U { T t; U() : t{M{1}} {} };
int main() { U u; return 0; }
