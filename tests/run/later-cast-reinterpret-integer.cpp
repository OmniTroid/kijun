// expect: not in the reference yet
// [expr.cast]/4: (long)&i is a reinterpret_cast ([expr.reinterpret.cast]/4); before S42 called ill-formed
int i;
int main() { long x = (long)&i; return x == 0; }
