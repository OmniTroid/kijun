// expect: ill-formed
// [expr.delete]/1 (S64): the operand shall be a prvalue of pointer to object type
int main() { delete[] 0; return 0; }
