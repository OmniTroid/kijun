// expect: ill-formed
// [dcl.fct.def.delete]/2, [class.copy.assign]/7: d = b selects B's copy assignment operator, named by the
// using-declarator and defined as deleted (a const member)
struct B { const int v = 0; };
struct D : B { using B::operator=; };
int main() { D d; B b; d = b; return 0; }
