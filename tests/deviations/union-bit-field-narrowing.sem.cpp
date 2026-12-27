// expect: exit 1
// [dcl.init.list]/7.4, [dcl.init.aggr]/4: a union's first member, a bit-field, list-initialized from a constant that
// fits its type, not its width: not narrowing; the stored value is implementation-defined (MODEL.md 14 [I]: 1)
union U { unsigned b : 3; int i; };
U u{9};
int main() { return u.b; }
