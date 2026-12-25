// expect: undefined: indirection through a past-the-end pointer [expr.unary.op]/1
// [expr.add]/4: subscript past an array member, though the class has room after it
struct S { int a[2]; int b; }; int main() { S s{{1, 2}, 3}; return s.a[2]; }
