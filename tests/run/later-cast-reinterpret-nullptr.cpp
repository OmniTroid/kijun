// expect: not in the reference yet
// [expr.cast]/4: (long)nullptr is a reinterpret_cast ([expr.reinterpret.cast]/4); before S42 called ill-formed
int main() { long x = (long)nullptr; return (int)x; }
