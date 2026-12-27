// expect: not in the reference yet
// [expr.cast]/4, /5: between pointers to unrelated incomplete classes a reinterpret_cast; before S42 called ill-formed
struct S;
struct T;
T* t;
int main() { S* p = (S*)t; return p != nullptr; }
