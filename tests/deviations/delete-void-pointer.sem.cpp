// expect: ill-formed
// [expr.delete]/1 (S63): the operand shall be a prvalue of pointer to object type, and void is no object type
int main() { int* p = new int; delete (void*)p; return 0; }
