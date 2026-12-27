// expect: exit 8
// [class.union.anon]/1, [basic.start.dynamic]/3: an anonymous union variable with a member of class type
// initialized by its default member initializer, dynamically, in the order of the definitions
int t = 0;
struct S { int x; S(int v) : x(v + t) {} };
int g() { t = 3; return 1; }
int z = g();
static union { S s = S(5); int i; };
int main() { return s.x; }
