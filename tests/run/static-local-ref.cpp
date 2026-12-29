// expect: exit 3
// [stmt.dcl]/3, [class.temporary]/6: a block variable of reference type with static storage duration, bound to a
// temporary whose lifetime it extends, dynamically initialized the first time control passes through its declaration
// (S59; before, not in the reference yet)
struct S { int v; S(int x) : v(x) {} };
int f() { static const S& r = S(3); return r.v; }
int main() { return f(); }
