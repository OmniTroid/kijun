// expect: exit 8
// [basic.scope.param]/1, [basic.scope.hiding]/1: a parameter hides a typedef-name of namespace scope;
// in `T T` the first is the type, the second the declarator-id ([basic.scope.pdecl]/1)
typedef int T;
int f(T T) { return T * 2; }
int main() { return f(4); }
