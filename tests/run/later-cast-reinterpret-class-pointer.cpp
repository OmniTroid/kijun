// expect: not in the reference yet
// [expr.cast]/4: (S*)&i, a pointer to an unrelated class, is a reinterpret_cast; before S42 called ill-formed
struct S { int a; };
int i;
int main() { S* p = (S*)&i; return p == nullptr; }
