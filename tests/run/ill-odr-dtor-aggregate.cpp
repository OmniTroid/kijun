// expect: ill-formed
// [dcl.init.aggr]/10: aggregate initialization potentially invokes the destructor of each element, odr-used
// ([basic.def.odr]/9) and not defined (/12; S89)
struct S { ~S(); };
struct A { S s; };
void g() { A a{}; }
int main() { return 0; }
