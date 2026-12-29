// expect: exit 1
// [intro.object]/12, [expr.const.const]/4: a constexpr constructor that initializes no member of the anonymous union
// leaves it without an active member; its members are inactive union elemental subobjects, which have no constituent
// values, so `a` is constant-initialized (S57)
struct A { union { int i; long l; }; int k; constexpr A() : k(1) {} };
constexpr A a;
int main() { return a.k; }
