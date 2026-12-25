// expect: ill-formed
// [expr.prim.this]/4: `this` is a prvalue
struct S { void f() { S* const* p = &this; } }; int main() { S s; s.f(); }
