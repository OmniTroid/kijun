// expect: ill-formed (no diagnostic required)
// [basic.def.odr]/8, [dcl.fct.default]/9: the same when every call gives the argument (S89)
int f();
void g(int = f()) {}
int main() { g(1); return 0; }
