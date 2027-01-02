// expect: exit 0
// [dcl.fct.def.delete]/2's note, [over.over]/2 (S92): an overload set with a deleted function, where the target selects another
void d(int) = delete;
int d(long) { return 3; }
int main() { int (*q)(long) = d; return q(0) - 3; }
