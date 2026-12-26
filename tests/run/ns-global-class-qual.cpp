// expect: exit 9
// [expr.prim.id.qual]/4: `::` designates the global namespace, in front of a class name too, and in
// a base-specifier, a declarator-id and an elaborated-type-specifier
struct C { static int m; int v = 4; };
int ::C::m = 5;
struct D : ::C { };
int main() { struct ::C* p = nullptr; D d; return ::C::m + d.v + (p ? 1 : 0); }
