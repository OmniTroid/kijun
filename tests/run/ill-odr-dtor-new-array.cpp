// expect: ill-formed (no diagnostic required)
// [expr.new]/26: an array new-expression of a class type potentially invokes its destructor, odr-used ([basic.def.odr]/9)
// and not defined (/12; S89)
struct S { ~S(); };
int main() { S* p = new S[2]; return p ? 0 : 1; }
