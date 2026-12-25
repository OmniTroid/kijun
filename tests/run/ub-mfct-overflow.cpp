// expect: undefined: signed integer overflow
// [expr.pre]/4: overflow in a member function
struct S { int v; int twice() { return v * 2; } }; int main() { S s{2000000000}; return s.twice(); }
