// expect: exit 1
// [dcl.init.list]/7.4, [dcl.init.aggr]/4: a designated bit-field member of a union, list-initialized from a constant
// that fits its type, not its width: not narrowing (MODEL.md 14 [I]: the bit-field holds 1)
union V { int i; unsigned b : 3; };
V v{.b = 9};
int main() { return v.b; }
