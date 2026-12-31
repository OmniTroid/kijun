// expect: exit 1
// [dcl.attr.grammar]/1, [dcl.name]/1, [dcl.ambig.res]/2: `int()` is no nofun-type-id, so `alignas(int())` is the
// constant-expression `int()`, value 0, which has no effect ([dcl.align]/4)
struct alignas(int()) S { char c; };
int main() { return alignof(S); }
