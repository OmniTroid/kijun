// expect: ill-formed
// [class.base.init]/13: a default member initializer binding the member's own reference member to a temporary
// expression, used by default-initialization (MODEL.md 14 [I]; S44)
struct M { int v; };
struct T { const M& m; };
struct U { T t{M{1}}; };
int main() { U u; return 0; }
