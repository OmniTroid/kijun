// expect: ill-formed
// [dcl.fct.def.delete]/4: a deleted definition of a member function outside its class is not its first declaration
struct S { void f(); };
void S::f() = delete;
int main() { return 0; }
