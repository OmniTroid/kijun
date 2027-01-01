// expect: ill-formed
// [dcl.fct.def.delete]/4: a deleted definition of a function that is not a member after a declaration of it
void f();
void f() = delete;
int main() { return 0; }
