// expect: not in the reference yet
// [expr.cast]/4: an enumeration to a pointer is a reinterpret_cast ([expr.reinterpret.cast]/5); before S42 called ill-formed
enum E { e };
int main() { int* p = (int*)e; return p != nullptr; }
