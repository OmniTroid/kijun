// expect: not in the reference yet
// [expr.cast]/4: int S::* to long S::* is a reinterpret_cast ([expr.reinterpret.cast]/10); before S42 called ill-formed
struct S { int a; long b; };
int main() { long S::* p = (long S::*)&S::a; return p == nullptr; }
