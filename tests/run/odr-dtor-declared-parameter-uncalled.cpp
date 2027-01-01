// expect: exit 0
// [expr.call]/7: a parameter is destroyed in the context of the call; a function with a parameter of class type that is never
// called invokes no destructor of it ([basic.def.odr]/9, /12; S89)
struct S { ~S(); };
void g(S) {}
int main() { return 0; }
