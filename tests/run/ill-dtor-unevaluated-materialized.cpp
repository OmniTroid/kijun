// expect: ill-formed
// [class.temporary]/1: the member access materializes a temporary even in an unevaluated operand,
// and the semantic restrictions hold as if it were created and destroyed: its destructor is deleted.
struct X { int v; ~X() = delete; };
int main() { return sizeof(X().v); }
