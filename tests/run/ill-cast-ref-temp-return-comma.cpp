// expect: ill-formed
// [stmt.return]/6: the returned reference is bound to a temporary expression, the right operand of a comma that is a
// static_cast's result ([class.temporary]/6's forms)
const int& f() { return (0, static_cast<const int&>(1)); }
int main() { return 0; }
