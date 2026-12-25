// expect: not in the reference yet
// [dcl.stc]/9: a mutable member
struct S { mutable int v = 1; };
int main() { const S s; s.v = 2; return s.v; }
