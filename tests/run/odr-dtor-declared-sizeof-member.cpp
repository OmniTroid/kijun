// expect: exit 0
// [class.temporary]/1: the temporary materialized in the unevaluated operand of sizeof keeps the semantic restrictions, but
// is not created, so its destructor is not odr-used (MODEL.md 14's S89 [I], docs/UNCLEAR.md's [basic.def.odr]/9 entry)
struct S { ~S(); int v; };
int main() { return sizeof(S{}.v) == sizeof(int) ? 0 : 1; }
