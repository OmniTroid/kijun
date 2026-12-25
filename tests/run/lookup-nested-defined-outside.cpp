// expect: exit 5
// [class.nest]/2, [basic.scope.class]/1: a nested class declared in its class and defined outside it;
// its members find the enclosing class's member types
struct O { typedef int T; struct I; };
struct O::I { T v = 5; };
int main() { O::I i; return i.v; }
