// expect: ill-formed
// [expr.delete]/1 (S64): std::nullptr_t is no pointer type
int main() { delete[] nullptr; return 0; }
