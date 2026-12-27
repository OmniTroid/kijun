// expect: not in the reference yet
// [expr.cast]/4: (int*)1 is a reinterpret_cast ([expr.reinterpret.cast]/5); before S42 called ill-formed
int main() { int* p = (int*)1; return p == nullptr; }
