// expect: exit 3
// [class.derived.general]/1, [expr.prim.id.qual]/4: a class-or-decltype may start with `::`, which
// designates the global namespace
struct B { int v; };
struct D : ::B { int w; };
int main() { D d{{1}, 2}; return d.v + d.w; }
