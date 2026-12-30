// expect: ill-formed
// [expr.delete]/1 (S64): the operand of an array delete expression shall be a prvalue of pointer to object type, and void is
// no object type
int main() { int* p = new int[2]; delete[] (void*)p; return 0; }
