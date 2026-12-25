// expect: ill-formed
// [class.dtor]/14, [dcl.fct.def.delete]/2: the variable's destructor is invoked at block exit, and it
// is deleted.
struct X { ~X() = delete; };
int main() { X x; return 0; }
