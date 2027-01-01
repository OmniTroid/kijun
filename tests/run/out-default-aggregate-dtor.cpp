// expect: exit 3
// [dcl.init.aggr]/1: a class whose destructor is explicitly defaulted after its first declaration is still an aggregate (it has
// no user-declared constructor), so aggregate initialization applies (S86)
struct S { int x; int y; ~S(); };
S::~S() = default;
S g = {1, 2};
int main() { S s{3}; return g.x + g.y + s.y; }
