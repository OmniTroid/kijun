// expect: ill-formed
// [except.throw]/3: an operand of type void would give an exception object of an incomplete type.
void g() {}
int main() { throw g(); }
