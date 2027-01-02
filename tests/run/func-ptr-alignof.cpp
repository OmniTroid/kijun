// expect: exit 0
// [expr.alignof]/1: the nofun-type-id `int(*)()` ([dcl.name]/1; S92, before a stop; before S47 called ill-formed, "expected
// ')'", a bug)
int main() { return alignof(int(*)()) == alignof(void*) ? 0 : 1; }
