// expect: exit 3
// [basic.scope.pdecl]/3, [basic.scope.hiding]/1: a local class hides one of namespace scope from
// its class-head on, so `S*` in its members is a pointer to the local class
struct S { int v = 1; };
int main() { struct S { S* p = nullptr; int w = 2; }; S s; return s.w + (s.p == nullptr); }
