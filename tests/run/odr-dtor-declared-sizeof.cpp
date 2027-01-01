// expect: exit 0
// [expr.context]/1, [basic.def.odr]/3: the operand of sizeof is unevaluated: a class prvalue there is not materialized and
// potentially invokes no destructor (MODEL.md 14's S89 [I]; unevaluated-prvalue-destructor), so ~S needs no definition
struct S { ~S(); int v; };
int main() { return sizeof(S{}) == sizeof(int) ? 0 : 1; }
