// expect: exit 111
// [expr.cond]/7, [expr.type]/4, [expr.eq]/3: pointers to the one V subobject through A and through B
// compare equal
struct V { int v; };
struct A : virtual V { };
struct B : virtual V { };
struct D : A, B { };
int main() { D d; A* pa = &d; B* pb = &d; V* x = true ? (V*)pa : pb; V* y = pa; V* z = pb; return (x == y) + (y == z) * 10 + (pa == static_cast<A*>(&d)) * 100; }
