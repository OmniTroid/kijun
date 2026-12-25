// expect: ill-formed
// [expr.prim.this]/6: `this` outside a member function
int main() { return this == nullptr; }
