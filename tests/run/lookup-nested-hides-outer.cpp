// expect: exit 21
// [basic.scope.hiding]/1, [class.nest]/1: a nested class hides a class of the same name of the
// enclosing namespace scope, inside the enclosing class only
struct I { int w = 1; };
struct O { struct I { int v = 2; }; I i; };
int main() { O o; I j; return o.i.v * 10 + j.w; }
