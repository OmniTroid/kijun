// expect: not in the reference yet
// [expr.cast]/4: (long*)&i is a reinterpret_cast ([expr.reinterpret.cast]/7), outside the subset; before S42 called ill-formed, a bug of earlier steps
int i;
int main() { long* p = (long*)&i; return p == nullptr; }
