// expect: exit 0
// [expr.new]/26: only a new-expression that creates an array of objects of class type potentially invokes the destructor;
// without a delete-expression nothing invokes ~S, which needs no definition ([basic.def.odr]/9, /12; S89)
struct S { ~S(); };
int main() { S* p = new S; return p ? 0 : 1; }
