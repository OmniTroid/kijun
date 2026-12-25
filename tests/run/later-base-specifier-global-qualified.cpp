// expect: not in the reference yet
// [class.derived.general]/1: a class-or-decltype may start with `::`, which the subset does not model.
struct B { int v; };
struct D : ::B { int w; };
int main() { D d{{1}, 2}; return d.v + d.w; }
