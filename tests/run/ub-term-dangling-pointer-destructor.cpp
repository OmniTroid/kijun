// expect: undefined: use of an object outside its lifetime [basic.life]
// [basic.start.term]/3, [expr.const.core]/2, [basic.compound]/6: d holds a pointer to an automatic object of main, whose storage
// has ended when termination begins; d's hypothetical destruction follows it, an operation that has undefined behavior, so d
// has no constant destruction (S58: the copy of the pointer value points into an allocation whose storage has ended, [I]);
// its destruction at run time follows it too.
struct D { const int* p; int v; constexpr ~D() { v = *p; } };
D d{nullptr, 1};
int main() { int x = 1; d.p = &x; return 0; }
