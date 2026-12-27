// expect: ill-formed
// [class.base.init]/8: a mem-initializer whose aggregate prvalue binds the member's reference member to a temporary
// expression (MODEL.md 14 [I]; S44)
struct M { int v; };
struct T { const M& m; };
struct U { T t; U() : t(T{M{1}}) {} };
int main() { U u; return 0; }
